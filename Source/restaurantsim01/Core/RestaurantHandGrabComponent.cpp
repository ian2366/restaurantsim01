#include "Core/RestaurantHandGrabComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Core/RestaurantDesktopModeComponent.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Core/RestaurantInteractable.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantPointerComponent.h"
#include "Core/RestaurantPunchComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Interaction/GlowGazeButtonComponent.h"
#include "Interaction/NeilItemVisuals.h"
#include "MotionControllerComponent.h"

URestaurantHandGrabComponent::URestaurantHandGrabComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void URestaurantHandGrabComponent::BeginPlay()
{
	Super::BeginPlay();

	TArray<URestaurantPunchComponent*> Fists;
	GetOwner()->GetComponents(Fists);
	for (URestaurantPunchComponent* Fist : Fists)
	{
		Fist->OnPunch.AddDynamic(this, &URestaurantHandGrabComponent::HandlePunch);
	}
}

void URestaurantHandGrabComponent::HandlePunch(AActor* HitActor, float HandSpeed)
{
	CancelPlace();
}

void URestaurantHandGrabComponent::CancelPlace()
{
	bPlaceCancelled = true;
}

URestaurantInventoryComponent* URestaurantHandGrabComponent::GetInventory() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
}

const USceneComponent* URestaurantHandGrabComponent::FindTrackedHand(FName ComponentName) const
{
	TInlineComponentArray<UMotionControllerComponent*> Hands(GetOwner());
	for (const UMotionControllerComponent* Hand : Hands)
	{
		if (Hand->GetFName() == ComponentName)
		{
			return Hand->IsTracked() ? Hand : nullptr;
		}
	}
	return nullptr;
}

bool URestaurantHandGrabComponent::IsHandSwinging() const
{
	TInlineComponentArray<URestaurantPunchComponent*> Fists(GetOwner());
	for (const URestaurantPunchComponent* Fist : Fists)
	{
		const USceneComponent* Parent = Fist->GetAttachParent();
		if (Parent && Parent->GetFName() == RightHandComponentName)
		{
			return Fist->GetHandSpeed() >= Fist->MinPunchSpeed;
		}
	}
	return false;
}

void URestaurantHandGrabComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!URestaurantDesktopModeComponent::IsVRActive())
	{
		return;
	}
	const USceneComponent* Right = FindTrackedHand(RightHandComponentName);
	const USceneComponent* Left = FindTrackedHand(LeftHandComponentName);
	if (Right)
	{
		UpdateGripAt(Right->GetComponentLocation());
		UpdateTouchAt(0, Right->GetComponentLocation());
	}
	if (Left)
	{
		UpdateTouchAt(1, Left->GetComponentLocation());
	}
}

bool URestaurantHandGrabComponent::IsTargetUsable(UObject* Target, EHandAction Action) const
{
	APawn* Pawn = Cast<APawn>(GetOwner());
	const URestaurantInventoryComponent* Inventory = GetInventory();
	if (!Inventory || Target->IsA<APawn>())
	{
		return false;
	}
	const bool bButton = Target->IsA<URestaurantGazeButtonComponent>();
	const ERestaurantItem Held = Inventory->GetSelectedItem();
	switch (Action)
	{
	case EHandAction::Take:
		// 按鈕不管手上有沒有東西都能拿（放進空格）；其他的要空手
		if (bButton ? (Touching[0] == Target || Touching[1] == Target) : Held != ERestaurantItem::None)
		{
			return false; // 正碰著的按鈕剛才已經觸發過，不要再給一個
		}
		break;
	case EHandAction::Place:
		if (bButton || Held == ERestaurantItem::None || Target == GrabSource.Get())
		{
			return false;
		}
		break;
	case EHandAction::Touch:
	{
		const UGlowGazeButtonComponent* Glow = Cast<UGlowGazeButtonComponent>(Target);
		if (!bButton || (Glow && Glow->bRefillOnTake))
		{
			return false;
		}
		break;
	}
	}
	return IRestaurantInteractable::Execute_CanInteract(Target, Pawn, Held);
}

UObject* URestaurantHandGrabComponent::FindTarget(const FVector& Hand, float Radius, EHandAction Action) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	// 跟光線用同一個頻道：光線指得到的，手也碰得到
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantHandGrab), false, GetOwner());
	World->OverlapMultiByChannel(Overlaps, Hand, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Radius), Params);

	UObject* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Component = Overlap.GetComponent();
		UObject* Target = Component ? URestaurantPointerComponent::FindInteractable(Component) : nullptr;
		if (!Target || !IsTargetUsable(Target, Action))
		{
			continue;
		}
		// 先比離表面多遠；手同時在好幾個範圍裡（都是 0）時比誰的中心近
		FVector Closest;
		const float Surface = FMath::Max(Component->GetClosestPointOnCollision(Hand, Closest), 0.f);
		const float Score = Surface + 0.01f * FVector::Dist(Hand, Component->Bounds.Origin);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Target;
		}
	}
	return Best;
}

UObject* URestaurantHandGrabComponent::GetTargetAt(FVector Hand, bool bPlace) const
{
	return FindTarget(Hand, GrabRadius, bPlace ? EHandAction::Place : EHandAction::Take);
}

bool URestaurantHandGrabComponent::PressGrip()
{
	const USceneComponent* Hand = URestaurantDesktopModeComponent::IsVRActive() ? FindTrackedHand(RightHandComponentName) : nullptr;
	return Hand && PressGripAt(Hand->GetComponentLocation());
}

void URestaurantHandGrabComponent::ReleaseGrip()
{
	const USceneComponent* Hand = FindTrackedHand(RightHandComponentName);
	if (Hand && !IsHandSwinging())
	{
		ReleaseGripAt(Hand->GetComponentLocation());
	}
	bGripping = false;
}

bool URestaurantHandGrabComponent::PressGripAt(const FVector& Hand)
{
	URestaurantInventoryComponent* Inventory = GetInventory();
	if (!Inventory)
	{
		return false;
	}
	bGripping = true;
	bPlaceCancelled = false;
	GrabSource = nullptr;

	UObject* Target = FindTarget(Hand, GrabRadius, EHandAction::Take);
	if (!Target)
	{
		// 沒東西可抓；手上有東西、旁邊能放的話，鬆開時會放
		return FindTarget(Hand, GrabRadius, EHandAction::Place) != nullptr;
	}

	const TArray<ERestaurantItem> Before = Inventory->GetSlots();
	APawn* Pawn = Cast<APawn>(GetOwner());
	URestaurantPointerComponent::InteractWith(Target, Pawn);
	GrabSource = Target;
	GrabLocation = Hand;

	// 冰箱的食材是放進第一個空格：選到那一格，手上才會拿著剛抓的東西
	if (Target->IsA<URestaurantGazeButtonComponent>())
	{
		const TArray<ERestaurantItem> After = Inventory->GetSlots();
		for (int32 Slot = 0; Slot < After.Num(); ++Slot)
		{
			if (Before.IsValidIndex(Slot) && Before[Slot] == ERestaurantItem::None && After[Slot] != ERestaurantItem::None)
			{
				Inventory->SetSelectedSlot(Slot);
				break;
			}
		}
	}
	UNeilItemVisuals::Rumble(Pawn, 0.3f, 0.06f);
	return true;
}

void URestaurantHandGrabComponent::UpdateGripAt(const FVector& Hand)
{
	if (GrabSource.IsValid() && FVector::Dist(Hand, GrabLocation) > LeaveDistance)
	{
		GrabSource = nullptr;
	}
}

bool URestaurantHandGrabComponent::ReleaseGripAt(const FVector& Hand)
{
	const bool bCanPlace = bGripping && !bPlaceCancelled;
	bGripping = false;
	UpdateGripAt(Hand);
	UObject* Target = bCanPlace ? FindTarget(Hand, GrabRadius, EHandAction::Place) : nullptr;
	GrabSource = nullptr;
	if (!Target)
	{
		return false;
	}
	APawn* Pawn = Cast<APawn>(GetOwner());
	URestaurantPointerComponent::InteractWith(Target, Pawn);
	UNeilItemVisuals::Rumble(Pawn, 0.3f, 0.06f);
	return true;
}

bool URestaurantHandGrabComponent::UpdateTouchAt(int32 HandIndex, const FVector& Hand)
{
	if (!bEnableTouch || !GetWorld() || HandIndex < 0 || HandIndex >= UE_ARRAY_COUNT(Touching))
	{
		return false;
	}
	// 碰著的按鈕：手要離開遠一點才算放開，不然在邊緣抖動會連按
	if (const UPrimitiveComponent* Current = Cast<UPrimitiveComponent>(Touching[HandIndex].Get()))
	{
		FVector Closest;
		if (Current->GetClosestPointOnCollision(Hand, Closest) <= TouchRadius + 3.f)
		{
			return false;
		}
	}
	Touching[HandIndex] = nullptr;

	UObject* Target = FindTarget(Hand, TouchRadius, EHandAction::Touch);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Target || Now - LastTouchTime < TouchCooldown)
	{
		return false;
	}
	Touching[HandIndex] = Target;
	LastTouchTime = Now;
	APawn* Pawn = Cast<APawn>(GetOwner());
	URestaurantPointerComponent::InteractWith(Target, Pawn);
	UNeilItemVisuals::Rumble(Pawn, 0.3f, 0.06f);
	return true;
}
