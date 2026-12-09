#include "UI/PointerHintActor.h"

#include "UI/PointerHintWidget.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantInteractable.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantPointerComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace PointerHintActor
{
	constexpr float MinViewDistance = 30.f;
	constexpr float MaxViewDistance = 700.f;

	/** 跟 URestaurantPointerComponent 一樣：命中的 Actor 或它的 Attach Parent 有實作互動介面就用那個 */
	AActor* FindInteractable(AActor* Actor)
	{
		for (AActor* It = Actor; It; It = It->GetAttachParentActor())
		{
			if (It->GetClass()->ImplementsInterface(URestaurantInteractable::StaticClass()))
			{
				return It;
			}
		}
		return nullptr;
	}
}

ARestaurantPointerHintActor::ARestaurantPointerHintActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // 光線（TG_PostPhysics）更新之後
	PrimaryActorTick.bTickEvenWhenPaused = true;     // 暫停時要能把提示藏起來
	SetCanBeDamaged(false);
	bReplicates = false;

	Panel = CreateDefaultSubobject<UWidgetComponent>(TEXT("Panel"));
	SetRootComponent(Panel);
	FRestaurantUIStyle::SetupWorldWidget(Panel);
	Panel->SetWidgetClass(UPointerHintWidget::StaticClass());
	Panel->SetDrawSize(UPointerHintWidget::DesignSize);
	Panel->SetPivot(FVector2D(0.5f, 1.f)); // 底邊中間對齊指到的點上方
	Panel->SetTranslucentSortPriority(104);
	Panel->SetVisibility(false);
}

UPointerHintWidget* ARestaurantPointerHintActor::GetHintWidget() const
{
	return Panel ? Cast<UPointerHintWidget>(Panel->GetUserWidgetObject()) : nullptr;
}

void ARestaurantPointerHintActor::HideHint()
{
	if (bVisible)
	{
		bVisible = false;
		Panel->SetVisibility(false);
	}
	LastTarget.Reset();
}

void ARestaurantPointerHintActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bMaterialApplied)
	{
		bMaterialApplied = true;
		if (UMaterialInterface* NoDepth = FRestaurantUIStyle::GetNoDepthWidgetMaterial())
		{
			Panel->SetMaterial(0, NoDepth); // 前面有東西也看得到
		}
	}

	UWorld* World = GetWorld();
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!World || !Pawn)
	{
		HideHint();
		return;
	}
	const URestaurantPointerComponent* Pointer = Pawn->FindComponentByClass<URestaurantPointerComponent>();
	const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>();
	// 指著的可以是 Actor（客人、水槽）或元件（凝視按鈕，#30）
	UObject* Target = Pointer ? Pointer->GetHoveredTarget() : nullptr;
	USceneComponent* TargetComponent = Cast<USceneComponent>(Target);
	AActor* TargetActor = TargetComponent ? TargetComponent->GetOwner() : Cast<AActor>(Target);
	if (!Pointer || !Camera || !Target || !TargetActor)
	{
		HideHint();
		return;
	}
	// 暫停中光線只認暫停選單上的按鈕（URestaurantPointerComponent 的規則），其他東西不顯示
	if (UGameplayStatics::IsGamePaused(this) && !TargetActor->PrimaryActorTick.bTickEvenWhenPaused)
	{
		HideHint();
		return;
	}

	const URestaurantInventoryComponent* Inventory = Pawn->FindComponentByClass<URestaurantInventoryComponent>();
	const ERestaurantItem Held = Inventory ? Inventory->GetSelectedItem() : ERestaurantItem::None;
	const FText Text = IRestaurantInteractable::Execute_GetInteractionText(Target, Pawn, Held);
	if (Text.IsEmpty())
	{
		HideHint();
		return;
	}
	const bool bCanInteract = IRestaurantInteractable::Execute_CanInteract(Target, Pawn, Held);
	if (TargetComponent && !bCanInteract)
	{
		// 凝視按鈕沒有「不能互動的原因」說明（例如物品欄滿了），文字只是按鈕名稱，不顯示免得誤會
		HideHint();
		return;
	}

	// 指到的點：跟光線一樣打一條射線；打到的不是同一個物件（很少見）就用物件的中心
	const FVector Start = Pointer->GetComponentLocation();
	const FVector End = Start + Pointer->GetForwardVector() * Pointer->MaxDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantPointerHint), false, Pawn);
	FHitResult Hit;
	FVector Point;
	if (World->LineTraceSingleByChannel(Hit, Start, End, Pointer->TraceChannel, Params)
		&& (TargetComponent ? Hit.GetComponent() == TargetComponent : PointerHintActor::FindInteractable(Hit.GetActor()) == TargetActor))
	{
		Point = Hit.ImpactPoint;
	}
	else if (TargetComponent)
	{
		Point = TargetComponent->Bounds.Origin;
	}
	else
	{
		FVector Origin, Extent;
		TargetActor->GetActorBounds(/*bOnlyCollidingComponents*/ true, Origin, Extent);
		Point = Origin;
	}

	const FVector Eye = Camera->GetComponentLocation();
	FVector ToEye = Eye - Point;
	const float Distance = FMath::Clamp(ToEye.Size(), PointerHintActor::MinViewDistance, PointerHintActor::MaxViewDistance);
	ToEye = ToEye.GetSafeNormal();
	const float Scale = CmPerPixelAtReference * Distance / ReferenceDistance;

	const FVector Desired = Point + ToEye * FMath::Min(PullTowardViewer, Distance * 0.3f) + FVector::UpVector * LiftPixels * Scale;
	const bool bNewTarget = !bVisible || LastTarget.Get() != Target;
	const FVector Location = bNewTarget ? Desired : FMath::VInterpTo(GetActorLocation(), Desired, DeltaSeconds, FollowSpeed);

	// 面向玩家、保持水平（+X 朝向眼睛）
	const FVector Facing = (Eye - Location).GetSafeNormal();
	const FRotator Rotation = FRotationMatrix::MakeFromXZ(Facing.IsNearlyZero() ? -Camera->GetForwardVector() : Facing, FVector::UpVector).Rotator();
	SetActorLocationAndRotation(Location, Rotation);
	Panel->SetRelativeScale3D(FVector(Scale));
	LastTarget = Target;

	if (!bVisible)
	{
		bVisible = true;
		Panel->SetVisibility(true);
	}
	if (UPointerHintWidget* Widget = GetHintWidget(); Widget && Widget->SetHint(Text, bCanInteract))
	{
		Panel->RequestRedraw();
	}
}
