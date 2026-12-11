#include "Systems/CustomerSpawner.h"

#include "Components/ArrowComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Systems/RestaurantDebug.h"
#include "Interaction/BloodStain.h"

ACustomerSpawner::ACustomerSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	// 根元件：有它才有 Location，可以在場景裡移動（放在門口）
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

#if WITH_EDITORONLY_DATA
	// 只在編輯器裡看得到的箭頭，方便在場景裡找到 Spawner（遊戲中看不到）
	if (UArrowComponent* Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Arrow")))
	{
		Arrow->SetupAttachment(RootComponent);
		Arrow->ArrowSize = 2.f;
		Arrow->ArrowColor = FColor::Orange;
	}
#endif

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
		Level->OnClosingStarted.AddDynamic(this, &ACustomerSpawner::HandleClosingStarted);
		Level->OnLevelEnded.AddDynamic(this, &ACustomerSpawner::HandleLevelEnded);
		Level->StartLevel(); // 場景裡有 Spawner 就開始一關
	}

	if (bSpawnFirstImmediately)
	{
		if (FirstSpawnDelay <= 0.f)
		{
			OnSpawnTimer();
		}
		else
		{
			// 用計時器：遊戲暫停（開始選單）時不會走，玩家按開始後才倒數
			GetWorldTimerManager().SetTimer(FirstSpawnTimer, this, &ACustomerSpawner::OnSpawnTimer, FirstSpawnDelay, false);
		}
	}
	ScheduleNextSpawn();
}

float ACustomerSpawner::GetSpawnIntervalAt(float ElapsedSeconds) const
{
	const float Alpha = SpawnRampTime > 0.f ? FMath::Clamp(ElapsedSeconds / SpawnRampTime, 0.f, 1.f) : 1.f;
	return FMath::Max(FMath::Lerp(SpawnIntervalStart, SpawnIntervalEnd, Alpha), 0.1f);
}

void ACustomerSpawner::ScheduleNextSpawn()
{
	// 越來越快（#31）：用「現在營業了幾秒」決定下一位隔多久來，所以每次都重新設定一次性的計時器
	const URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>();
	const float Elapsed = Level ? Level->GetElapsedTime() : 0.f;
	GetWorldTimerManager().SetTimer(SpawnTimer, this, &ACustomerSpawner::OnRegularSpawnTimer, GetSpawnIntervalAt(Elapsed), false);
}

void ACustomerSpawner::OnRegularSpawnTimer()
{
	OnSpawnTimer();
	if (IsLevelPlaying()) // 打烊或失敗後就不再排下一位
	{
		ScheduleNextSpawn();
	}
}

void ACustomerSpawner::StopSpawning()
{
	GetWorldTimerManager().ClearTimer(SpawnTimer);
	GetWorldTimerManager().ClearTimer(FirstSpawnTimer);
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
		if (ACustomer* Customer = SpawnCustomer())
		{
			SeatCustomer(Customer, FreeSeat); // 從門口走去座位
		}
	}
	else if (Queue.Num() < MaxQueueLength)
	{
		if (ACustomer* Customer = SpawnCustomer())
		{
			Queue.Add(Customer);
			Customer->MoveToSpot(GetQueueSpot(Queue.Num() - 1)); // 從門口走去排隊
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
	TArray<int32> FreeSeats;
	for (int32 i = 0; i < Seats.Num(); ++i)
	{
		const FCustomerSeat& Seat = Seats[i];
		// neil（#44）：凳子上的番茄醬還沒清乾淨，不安排客人
		if (Seat.SeatPoint && !IsValid(Seat.Occupant)
			&& !ABloodStain::IsSeatStained(this, Seat.SeatPoint->GetActorLocation()))
		{
			FreeSeats.Add(i);
		}
	}
	// 隨機選一個空位：不會永遠先坐離廚房最遠的 1 號桌
	return FreeSeats.Num() > 0 ? FreeSeats[FMath::RandRange(0, FreeSeats.Num() - 1)] : INDEX_NONE;
}

ACustomer* ACustomerSpawner::SpawnCustomer()
{
	if (!CustomerClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("CustomerSpawner %s: CustomerClass is not set"), *GetName());
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	// 在門口（Spawner 的位置）生成。Spawner 的位置 = 客人身體中心（離地約 90 cm），跟排隊點一樣
	ACustomer* Customer = GetWorld()->SpawnActor<ACustomer>(CustomerClass, GetActorTransform(), Params);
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

void ACustomerSpawner::HandleSeatStainCleaned(ABloodStain* Stain)
{
	TrySeatFromQueue(); // 裡面會檢查關卡還在進行、有沒有空位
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
		Seat.Occupant = nullptr; // 企劃（#31）：不留髒碗，座位馬上空出來

		// 坐著被打倒：凳子上有番茄醬時 FindFreeSeat 會跳過這個座位，清乾淨的那一刻再讓排隊的人入座（#44）
		if (ABloodStain* Stain = Cast<ABloodStain>(Customer->GetBloodStain()))
		{
			Stain->OnCleaned.AddUniqueDynamic(this, &ACustomerSpawner::HandleSeatStainCleaned);
		}

		TrySeatFromQueue(); // 排隊的人馬上入座
		CheckClosingFinished(); // 打烊中：最後一位客人走了就過關
		return;
	}
}

void ACustomerSpawner::HandleClosingStarted()
{
	// 時間到，打烊：不再來客人，排隊的客人離開（不扣分）。座位上的客人照常服務。
	StopSpawning();

	const TArray<TObjectPtr<ACustomer>> Leaving = Queue;
	Queue.Empty(); // 先清空：客人離開時 HandleCustomerLeft 不用再處理隊伍
	for (ACustomer* Customer : Leaving)
	{
		if (IsValid(Customer))
		{
			Customer->SendAway(/*bAngry=*/false);
		}
	}

	CheckClosingFinished(); // 座位本來就沒人：馬上過關
}

void ACustomerSpawner::HandleLevelEnded(ERestaurantLevelState Result)
{
	StopSpawning();

	// 評分扣到 0（Failed）：所有客人（排隊和座位上）生氣離開。
	// 過關（Cleared）：打烊後過關的話場上已經沒人；服務滿 ClearServedCount 位提早過關時，剩下的客人開心離開。
	const bool bAngry = Result == ERestaurantLevelState::Failed;
	TArray<ACustomer*> Everyone;
	for (ACustomer* Customer : Queue)
	{
		Everyone.Add(Customer);
	}
	for (const FCustomerSeat& Seat : Seats)
	{
		Everyone.Add(Seat.Occupant);
	}
	for (ACustomer* Customer : Everyone)
	{
		if (IsValid(Customer))
		{
			Customer->SendAway(bAngry);
		}
	}
}

bool ACustomerSpawner::HasSeatedCustomer() const
{
	for (const FCustomerSeat& Seat : Seats)
	{
		if (IsValid(Seat.Occupant) && !Seat.Occupant->IsLeaving())
		{
			return true;
		}
	}
	return false;
}

void ACustomerSpawner::CheckClosingFinished()
{
	URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>();
	if (Level && Level->IsClosing() && !HasSeatedCustomer())
	{
		Level->FinishClosing(); // 打烊後座位上的客人都走了 → 過關
	}
}
