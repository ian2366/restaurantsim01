#include "Core/RestaurantPointerComponent.h"

#include "Core/RestaurantInteractable.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

namespace
{
	/** 往上找：命中的 Actor 或它的 Attach Parent 有實作互動介面就用那個 */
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

URestaurantPointerComponent::URestaurantPointerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void URestaurantPointerComponent::BeginPlay()
{
	Super::BeginPlay();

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

	AActor* NewHovered = bHit ? FindInteractable(Hit.GetActor()) : nullptr;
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
	AActor* Target = HoveredActor.Get();
	if (!Target)
	{
		return FText::GetEmpty();
	}
	return IRestaurantInteractable::Execute_GetInteractionText(Target, Cast<APawn>(GetOwner()), HeldItem);
}

ERestaurantItem URestaurantPointerComponent::TryInteract(APawn* InstigatorPawn, ERestaurantItem HeldItem, bool& bOutInteracted)
{
	bOutInteracted = false;
	AActor* Target = HoveredActor.Get();
	if (!Target || !IRestaurantInteractable::Execute_CanInteract(Target, InstigatorPawn, HeldItem))
	{
		return HeldItem;
	}
	bOutInteracted = true;
	return IRestaurantInteractable::Execute_Interact(Target, InstigatorPawn, HeldItem);
}
