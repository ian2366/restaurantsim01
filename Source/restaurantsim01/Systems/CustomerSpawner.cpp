#include "Systems/CustomerSpawner.h"

#include "Engine/World.h"
#include "TimerManager.h"
#include "Systems/DirtyBowl.h"
#include "Systems/RestaurantDebug.h"

ACustomerSpawner::ACustomerSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	DirtyBowlClass = ADirtyBowl::StaticClass();
	ServingSpotClass = AServingSpot::StaticClass();
}

void ACustomerSpawner::BeginPlay()
{
	Super::BeginPlay();

	// 每個座位的桌面放一個上菜點
	if (ServingSpotClass)
	{
		for (FCustomerSeat& Seat : Seats)
		{
			if (Seat.TablePoint)
			{
				Seat.ServingSpot = GetWorld()->SpawnActor<AServingSpot>(ServingSpotClass, Seat.TablePoint->GetActorTransform());
			}
		}
	}

	if (URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>())
	{
		Level->OnLevelEnded.AddDynamic(this, &ACustomerSpawner::HandleLevelEnded);
		Level->StartLevel(); // 場景裡有 Spawner 就開始一關
	}

	if (bSpawnFirstImmediately)
	{
		OnSpawnTimer();
	}
	GetWorldTimerManager().SetTimer(SpawnTimer, this, &ACustomerSpawner::OnSpawnTimer, SpawnInterval, true);
}

void ACustomerSpawner::StopSpawning()
{
	GetWorldTimerManager().ClearTimer(SpawnTimer);
}

bool ACustomerSpawner::IsLevelPlaying() const
{
	const URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>();
	return !Level || Level->IsPlaying(); // 沒有關卡系統（例如編輯器預覽）就當作進行中
}

void ACustomerSpawner::OnSpawnTimer()
{
	if (!IsLevelPlaying())
	{
		return;
	}

	// 有人在排隊的話，新客人排到後面，不能插隊
	const int32 FreeSeat = Queue.Num() == 0 ? FindFreeSeat() : INDEX_NONE;
	if (FreeSeat != INDEX_NONE)
	{
		if (ACustomer* Customer = SpawnCustomer(Seats[FreeSeat].SeatPoint))
		{
			SeatCustomer(Customer, FreeSeat);
		}
	}
	else if (Queue.Num() < MaxQueueLength)
	{
		if (ACustomer* Customer = SpawnCustomer(GetQueueSpot(Queue.Num())))
		{
			Queue.Add(Customer);
			RestaurantDebug::Print(FString::Printf(TEXT("Queue: %d / %d"), Queue.Num(), MaxQueueLength));
		}
	}
	else
	{
		// 排隊滿了：這位客人直接不來，不扣分（企劃確認）
		RestaurantDebug::Print(TEXT("Queue full, customer did not come"));
	}
}

int32 ACustomerSpawner::FindFreeSeat() const
{
	for (int32 i = 0; i < Seats.Num(); ++i)
	{
		const FCustomerSeat& Seat = Seats[i];
		// 企劃：髒碗沒拿走之前，座位不能坐
		if (Seat.SeatPoint && !IsValid(Seat.Occupant) && !IsValid(Seat.DirtyBowl))
		{
			return i;
		}
	}
	return INDEX_NONE;
}

ACustomer* ACustomerSpawner::SpawnCustomer(AActor* Spot)
{
	if (!CustomerClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("CustomerSpawner %s: CustomerClass is not set"), *GetName());
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	const FTransform SpawnTransform = Spot ? Spot->GetActorTransform() : GetActorTransform();
	ACustomer* Customer = GetWorld()->SpawnActor<ACustomer>(CustomerClass, SpawnTransform, Params);
	if (!Customer)
	{
		return nullptr;
	}

	Customer->OnLeft.AddDynamic(this, &ACustomerSpawner::HandleCustomerLeft);
	Customer->StartWaiting(); // 一到店就開始計時（排隊中也算）
	return Customer;
}

void ACustomerSpawner::SeatCustomer(ACustomer* Customer, int32 SeatIndex)
{
	FCustomerSeat& Seat = Seats[SeatIndex];
	Seat.Occupant = Customer;
	Customer->MoveToSpot(Seat.SeatPoint);
	if (Seat.ServingSpot)
	{
		Seat.ServingSpot->SetCustomer(Customer); // 要在 StartOrder 之前，才收得到點餐事件
	}
	Customer->StartOrder(SeatIndex);
}

void ACustomerSpawner::TrySeatFromQueue()
{
	if (!IsLevelPlaying())
	{
		return;
	}

	while (Queue.Num() > 0)
	{
		const int32 FreeSeat = FindFreeSeat();
		if (FreeSeat == INDEX_NONE)
		{
			break;
		}

		ACustomer* Next = Queue[0];
		Queue.RemoveAt(0);
		if (IsValid(Next) && !Next->IsLeaving())
		{
			SeatCustomer(Next, FreeSeat);
		}
	}
	UpdateQueuePositions();
}

void ACustomerSpawner::UpdateQueuePositions()
{
	for (int32 i = 0; i < Queue.Num(); ++i)
	{
		if (IsValid(Queue[i]))
		{
			Queue[i]->MoveToSpot(GetQueueSpot(i));
		}
	}
}

AActor* ACustomerSpawner::GetQueueSpot(int32 QueueIndex) const
{
	if (QueuePoints.Num() == 0)
	{
		return nullptr;
	}
	return QueuePoints[FMath::Min(QueueIndex, QueuePoints.Num() - 1)];
}

void ACustomerSpawner::HandleCustomerLeft(ACustomer* Customer, ECustomerLeaveReason Reason)
{
	// 1. 排隊中的客人等到紅燈離開：從隊伍拿掉，後面的人往前
	const int32 QueueIndex = Queue.IndexOfByKey(Customer);
	if (QueueIndex != INDEX_NONE)
	{
		Queue.RemoveAt(QueueIndex);
		UpdateQueuePositions();
		return;
	}

	// 2. 坐著的客人離開
	for (int32 i = 0; i < Seats.Num(); ++i)
	{
		FCustomerSeat& Seat = Seats[i];
		if (Seat.Occupant != Customer)
		{
			continue;
		}
		Seat.Occupant = nullptr;

		// 企劃：吃完的客人會留下髒碗，要拿到水槽洗
		if (Reason == ECustomerLeaveReason::Served && DirtyBowlClass && Seat.TablePoint)
		{
			if (AActor* Bowl = GetWorld()->SpawnActor<AActor>(DirtyBowlClass, Seat.TablePoint->GetActorTransform()))
			{
				Seat.DirtyBowl = Bowl;
				RestaurantDebug::Print(FString::Printf(TEXT("Dirty bowl on table %d, seat blocked"), i + 1));
				Bowl->OnDestroyed.AddDynamic(this, &ACustomerSpawner::HandleBowlDestroyed);
			}
		}

		TrySeatFromQueue(); // 沒有髒碗的話，排隊的人可以馬上入座
		return;
	}
}

void ACustomerSpawner::NotifyDirtyBowlRemoved(AActor* Bowl)
{
	if (!Bowl)
	{
		return;
	}

	for (FCustomerSeat& Seat : Seats)
	{
		if (Seat.DirtyBowl == Bowl)
		{
			Bowl->OnDestroyed.RemoveDynamic(this, &ACustomerSpawner::HandleBowlDestroyed);
			Seat.DirtyBowl = nullptr;
			RestaurantDebug::Print(TEXT("Dirty bowl removed, seat free"));
			TrySeatFromQueue();
			return;
		}
	}
}

void ACustomerSpawner::HandleBowlDestroyed(AActor* DestroyedActor)
{
	NotifyDirtyBowlRemoved(DestroyedActor);
}

void ACustomerSpawner::HandleLevelEnded(ERestaurantLevelState Result)
{
	StopSpawning();
}
