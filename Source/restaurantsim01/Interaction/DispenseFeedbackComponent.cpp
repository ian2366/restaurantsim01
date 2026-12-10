#include "Interaction/DispenseFeedbackComponent.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Interaction/ItemFlyout.h"
#include "Interaction/NeilItemVisuals.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	const FName TagDuringPour(TEXT("DuringPour"));
	const FName TagFill(TEXT("Fill"));
	const FName TagHide(TEXT("HideOnDispense"));
	const FName TagOrigin(TEXT("DispenseOrigin"));

	/** 開始出貨到真的彈出成品之間的空檔（打嗝壓到最扁的時候） */
	constexpr float PreDelay = 0.1f;
	/** 按鈕彈回來要多久 */
	constexpr float PressReturn = 0.35f;
	/** 跳起來在空中多久 */
	constexpr float HopTime = 0.28f;
}

UDispenseFeedbackComponent::UDispenseFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UDispenseFeedbackComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	TArray<USceneComponent*> Comps;
	Owner->GetComponents<USceneComponent>(Comps);
	for (USceneComponent* Comp : Comps)
	{
		if (Comp->ComponentHasTag(TagDuringPour))
		{
			PourComps.Add(Comp);
		}
		if (Comp->ComponentHasTag(TagFill))
		{
			FillComps.Add(Comp);
			FillBase.Add(Comp->GetRelativeLocation());
			FillBaseScale.Add(Comp->GetRelativeScale3D());
		}
		if (Comp->ComponentHasTag(TagHide))
		{
			HideComps.Add(Comp);
		}
		if (Comp->ComponentHasTag(TagOrigin))
		{
			Origin = Comp;
		}
	}
	SetTagged(PourComps, false);
	ApplyFill(0.f); // 一開始是空杯
	if (USceneComponent* Root = Owner->GetRootComponent())
	{
		RootBaseScale = Root->GetRelativeScale3D();
		RootBaseLocation = Root->GetRelativeLocation();
		RootBaseRotation = Root->GetRelativeRotation();
	}

	if (DemoItem != ERestaurantItem::None)
	{
		Owner->CustomTimeDilation = DemoTimeDilation;
		// 從給這個物品的按鈕出貨（找不到就用第一顆）
		USceneComponent* DemoSource = nullptr;
		TArray<URestaurantGazeButtonComponent*> Buttons;
		Owner->GetComponents<URestaurantGazeButtonComponent>(Buttons);
		for (URestaurantGazeButtonComponent* Button : Buttons)
		{
			if (!DemoSource || Button->GiveItem == DemoItem)
			{
				DemoSource = Button;
			}
		}
		TWeakObjectPtr<USceneComponent> WeakSource(DemoSource);
		Owner->GetWorldTimerManager().SetTimer(DemoTimer, [this, WeakSource]()
		{
			Dispense(DemoItem, UGameplayStatics::GetPlayerPawn(this, 0), WeakSource.Get());
		}, DemoInterval, true, DemoInterval);
	}
}

void UDispenseFeedbackComponent::SetTagged(const TArray<TObjectPtr<USceneComponent>>& Comps, bool bVisible)
{
	for (USceneComponent* Comp : Comps)
	{
		if (Comp)
		{
			Comp->SetVisibility(bVisible, true);
		}
	}
}

void UDispenseFeedbackComponent::Dispense(ERestaurantItem Item, APawn* Viewer, USceneComponent* Source)
{
	// 上一個還在倒：先讓它飛走，不要吃掉
	if (IsBusy() && !bReleased)
	{
		Release();
	}
	PendingItem = Item;
	Pawn = Viewer;
	SourceComp = Source;
	Time = 0.f;
	bReleased = false;
	bPourStarted = false;
	SetTagged(HideComps, true);
	ApplyFill(0.f);
	RestorePressed();
	if (PressDepth > 0.f && Source)
	{
		PressedComp = Source;
		PressedBase = Source->GetRelativeLocation();
	}
	UNeilItemVisuals::Rumble(Viewer, Rumble * 0.4f, 0.05f);
	UNeilItemVisuals::PlaySound(this, StartSound, Source ? Source->GetComponentLocation() : GetOwner()->GetActorLocation());
	SetComponentTickEnabled(true);
}

void UDispenseFeedbackComponent::Release()
{
	bReleased = true;
	SetTagged(PourComps, false);
	SetTagged(HideComps, false);

	FVector From = FVector::ZeroVector;
	if (Origin)
	{
		From = Origin->GetComponentLocation();
	}
	else if (const USceneComponent* Src = SourceComp.Get())
	{
		// 從按鈕往外一點點，才不會卡在門裡
		From = Src->GetComponentLocation() + GetOwner()->GetActorForwardVector() * 8.f;
	}
	else
	{
		From = GetOwner()->GetActorLocation();
	}
	if (AItemFlyout* Flyout = AItemFlyout::Spawn(this, PendingItem, From, Pawn.Get(), FlyoutSize))
	{
		Flyout->CustomTimeDilation = GetOwner()->CustomTimeDilation;
	}
	UNeilItemVisuals::Rumble(Pawn.Get(), Rumble, 0.1f);
	UNeilItemVisuals::PlaySound(this, PopSound, From);
}

void UDispenseFeedbackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Time < 0.f)
	{
		SetComponentTickEnabled(false);
		return;
	}
	Time += DeltaTime;

	// 1) 打嗝：壓扁 → 拉長（拉長時跳起來）→ 回原狀，同時左右晃
	const float HopStart = WobbleDuration / 3.f; // 從壓扁彈起來的那一刻
	if (USceneComponent* Root = GetOwner()->GetRootComponent())
	{
		const float U = FMath::Clamp(Time / WobbleDuration, 0.f, 1.f);
		const float K = U >= 1.f ? 0.f : FMath::Sin(U * 3.f * PI) * (1.f - U);
		Root->SetRelativeScale3D(RootBaseScale * FVector(1.f + 0.5f * WobbleAmount * K, 1.f + 0.5f * WobbleAmount * K, 1.f - WobbleAmount * K));

		const float H = FMath::Clamp((Time - HopStart) / HopTime, 0.f, 1.f);
		const float Hop = HopHeight * FMath::Sin(H * PI);
		Root->SetRelativeLocation(RootBaseLocation + FVector(0.f, 0.f, Hop));

		const float Roll = U >= 1.f ? 0.f : ShakeAngle * FMath::Sin(U * 4.f * PI) * (1.f - U);
		const FQuat Tilt(FVector::ForwardVector, FMath::DegreesToRadians(Roll));
		Root->SetRelativeRotation(RootBaseRotation.Quaternion() * Tilt);
	}

	// 1b) 按鈕：先壓進去，彈出成品時彈回來（稍微彈過頭）
	if (USceneComponent* Pressed = PressedComp.Get())
	{
		float Offset = 0.f;
		if (Time < PreDelay)
		{
			Offset = -PressDepth * FMath::Sin(0.5f * PI * Time / PreDelay);
		}
		else
		{
			const float V = (Time - PreDelay) / PressReturn;
			Offset = V >= 1.f ? 0.f : -PressDepth * (1.f - V) * FMath::Cos(V * 2.5f * PI);
		}
		Pressed->SetRelativeLocation(PressedBase + FVector(Offset, 0.f, 0.f));
		if (Time >= PreDelay + PressReturn)
		{
			RestorePressed();
		}
	}

	// 2) 倒：咖啡流出現，液面升上來
	const float ReleaseTime = PreDelay + PourDuration;
	if (!bReleased)
	{
		if (PourDuration > 0.f && Time >= PreDelay)
		{
			SetTagged(PourComps, true);
			if (!bPourStarted)
			{
				bPourStarted = true;
				UNeilItemVisuals::PlaySound(this, PourSound, Origin ? Origin->GetComponentLocation() : GetOwner()->GetActorLocation(), 0.04f);
			}
			ApplyFill(FMath::Clamp((Time - PreDelay) / PourDuration, 0.f, 1.f));
		}
		// 3) 彈出成品
		if (Time >= ReleaseTime)
		{
			Release();
		}
	}

	// 4) 一段時間後「下一杯」出現（空杯）
	const float EndTime = FMath::Max3(ReleaseTime + RespawnDelay, FMath::Max(WobbleDuration, HopStart + HopTime), PreDelay + PressReturn);
	if (bReleased && Time >= ReleaseTime + RespawnDelay)
	{
		ApplyFill(0.f);
		SetTagged(HideComps, true);
	}
	if (Time >= EndTime)
	{
		if (USceneComponent* Root = GetOwner()->GetRootComponent())
		{
			Root->SetRelativeScale3D(RootBaseScale);
			Root->SetRelativeLocation(RootBaseLocation);
			Root->SetRelativeRotation(RootBaseRotation);
		}
		RestorePressed();
		Time = -1.f;
		SetComponentTickEnabled(false);
	}
}

void UDispenseFeedbackComponent::RestorePressed()
{
	if (USceneComponent* Pressed = PressedComp.Get())
	{
		Pressed->SetRelativeLocation(PressedBase);
	}
	PressedComp.Reset();
}

void UDispenseFeedbackComponent::ApplyFill(float Amount)
{
	const float Spread = FMath::Lerp(FillScaleStart, 1.f, Amount);
	for (int32 i = 0; i < FillComps.Num(); ++i)
	{
		if (USceneComponent* Comp = FillComps[i])
		{
			Comp->SetRelativeLocation(FillBase[i] + FillOffset * (1.f - Amount));
			Comp->SetRelativeScale3D(FillBaseScale[i] * FVector(Spread, Spread, 1.f));
		}
	}
}
