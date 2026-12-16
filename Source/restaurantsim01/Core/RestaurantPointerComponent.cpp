#include "Core/RestaurantPointerComponent.h"

#include "Core/RestaurantInteractable.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

namespace
{
	bool IsInteractable(const UObject* Object)
	{
		return Object && Object->GetClass()->ImplementsInterface(URestaurantInteractable::StaticClass());
	}

	AActor* GetTargetActor(UObject* Target)
	{
		if (AActor* Actor = Cast<AActor>(Target))
		{
			return Actor;
		}
		const UActorComponent* Component = Cast<UActorComponent>(Target);
		return Component ? Component->GetOwner() : nullptr;
	}
}

URestaurantPointerComponent::URestaurantPointerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	PrimaryComponentTick.bTickEvenWhenPaused = true; // 暫停選單也要能用光線＋扳機選
}

UObject* URestaurantPointerComponent::FindInteractable(USceneComponent* HitComponent)
{
	AActor* HitActor = HitComponent ? HitComponent->GetOwner() : nullptr;

	// 先找打到的元件（和它在同一個 Actor 裡的父元件），例如冰箱上的某一個凝視按鈕
	for (USceneComponent* Component = HitComponent; Component && Component->GetOwner() == HitActor; Component = Component->GetAttachParent())
	{
		if (IsInteractable(Component))
		{
			return Component;
		}
	}

	// 再找 Actor 和它的 Attach Parent，例如客人、水槽
	for (AActor* Actor = HitActor; Actor; Actor = Actor->GetAttachParentActor())
	{
		if (IsInteractable(Actor))
		{
			return Actor;
		}
	}
	return nullptr;
}

bool URestaurantPointerComponent::InteractWith(UObject* Target, APawn* Pawn)
{
	URestaurantInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
	if (!Target || !Inventory)
	{
		return false;
	}
	const int32 Slot = Inventory->GetSelectedSlot();
	const ERestaurantItem Held = Inventory->GetItemAt(Slot);
	if (!IRestaurantInteractable::Execute_CanInteract(Target, Pawn, Held))
	{
		return false;
	}
	const ERestaurantItem Result = IRestaurantInteractable::Execute_Interact(Target, Pawn, Held);
	if (Result != Held)
	{
		Inventory->SetItemAt(Slot, Result);
	}
	return true;
}

UObject* URestaurantPointerComponent::FindInteractableTarget(const FHitResult& Hit) const
{
	UObject* Found = FindInteractable(Hit.GetComponent());

	// 暫停中只認暫停選單（Actor 有勾 Tick Even When Paused）
	if (Found && GetWorld()->IsPaused())
	{
		const AActor* FoundActor = GetTargetActor(Found);
		if (!FoundActor || !FoundActor->PrimaryActorTick.bTickEvenWhenPaused)
		{
			Found = nullptr;
		}
	}
	return Found;
}

AActor* URestaurantPointerComponent::GetHoveredTargetActor() const
{
	return GetTargetActor(HoveredTarget.Get());
}

void URestaurantPointerComponent::BeginPlay()
{
	Super::BeginPlay();

	// 光線掛在手把底下：暫停中手把的位置也要更新，光線才會跟著手動
	if (USceneComponent* Parent = GetAttachParent())
	{
		Parent->SetTickableWhenPaused(true);
	}

	if (bShowBeam && GetOwner())
	{
		// 用引擎內建的圓柱當光線（高 100、半徑 50，沿 Z 軸）
		if (UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
		{
			Beam = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("RestaurantPointerBeam"));
			Beam->SetStaticMesh(Cylinder);
			Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Beam->SetCastShadow(false);
			Beam->SetupAttachment(this);
			Beam->RegisterComponent();
			UpdateBeam(MaxDistance);
		}
	}
}

void URestaurantPointerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Beam)
	{
		Beam->DestroyComponent();
		Beam = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void URestaurantPointerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const FVector Start = GetComponentLocation();
	const FVector End = Start + GetForwardVector() * MaxDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantPointer), /*bTraceComplex*/ false, GetOwner());
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, Params);

	UObject* NewTarget = bHit ? FindInteractableTarget(Hit) : nullptr;
	HoveredTarget = NewTarget;

	AActor* NewHovered = Cast<AActor>(NewTarget);
	if (NewHovered != HoveredActor.Get())
	{
		HoveredActor = NewHovered;
		OnHoverChanged.Broadcast(NewHovered);
	}

	UpdateBeam(bHit ? Hit.Distance : MaxDistance);
}

void URestaurantPointerComponent::UpdateBeam(float Length)
{
	if (!Beam)
	{
		return;
	}
	Beam->SetVisibility(bShowBeam);
	// 圓柱沿 Z 軸、中心在原點：轉成沿 X（前方），往前移一半長度
	const float Diameter = BeamThickness / 100.f;
	Beam->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Beam->SetRelativeLocation(FVector(Length * 0.5f, 0.f, 0.f));
	Beam->SetRelativeScale3D(FVector(Diameter, Diameter, FMath::Max(Length, 1.f) / 100.f));
}

FText URestaurantPointerComponent::GetHoveredInteractionText(ERestaurantItem HeldItem) const
{
	UObject* Target = HoveredTarget.Get();
	if (!Target)
	{
		return FText::GetEmpty();
	}
	return IRestaurantInteractable::Execute_GetInteractionText(Target, Cast<APawn>(GetOwner()), HeldItem);
}

ERestaurantItem URestaurantPointerComponent::TryInteract(APawn* InstigatorPawn, ERestaurantItem HeldItem, bool& bOutInteracted)
{
	bOutInteracted = false;
	UObject* Target = HoveredTarget.Get();
	if (!Target || !IRestaurantInteractable::Execute_CanInteract(Target, InstigatorPawn, HeldItem))
	{
		return HeldItem;
	}
	bOutInteracted = true;
	return IRestaurantInteractable::Execute_Interact(Target, InstigatorPawn, HeldItem);
}
