#include "Systems/DirtyBowl.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Systems/RestaurantDebug.h"

#define LOCTEXT_NAMESPACE "RestaurantDirtyBowl"

ADirtyBowl::ADirtyBowl()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	// 預設用 rayyo 的髒碗模型（軸心在碗底、真實公分大小、自己的碰撞）
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> BowlModel(TEXT("/Game/Art/Props/SM_DirtyBowl.SM_DirtyBowl"));
	if (BowlModel.Succeeded())
	{
		Mesh->SetStaticMesh(BowlModel.Get());
	}
	else
	{
		// 找不到模型：引擎內建圓柱壓扁當替代品（直徑 20 cm、高 5 cm）
		static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (Cylinder.Succeeded())
		{
			Mesh->SetStaticMesh(Cylinder.Get());
		}
		Mesh->SetRelativeScale3D(FVector(0.2f, 0.2f, 0.05f));
	}

	// 光線要指得到：BlockAllDynamic 會擋 Visibility
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
}

FText ADirtyBowl::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	return CanInteract_Implementation(InteractingPawn, HeldItem) ? LOCTEXT("PickUp", "拿起髒碗") : FText::GetEmpty();
}

bool ADirtyBowl::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	return HeldItem == ERestaurantItem::None; // 選的那格要是空的
}

ERestaurantItem ADirtyBowl::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	if (!CanInteract_Implementation(InteractingPawn, HeldItem))
	{
		return HeldItem;
	}
	RestaurantDebug::Print(TEXT("Picked up dirty bowl"));
	Destroy(); // CustomerSpawner 會收到 OnDestroyed，座位空出來
	return ERestaurantItem::DirtyBowl;
}

#undef LOCTEXT_NAMESPACE
