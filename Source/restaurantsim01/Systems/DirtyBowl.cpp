#include "Systems/DirtyBowl.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Systems/RestaurantDebug.h"

#define LOCTEXT_NAMESPACE "RestaurantDirtyBowl"

ADirtyBowl::ADirtyBowl()
{
	PrimaryActorTick.bCanEverTick = false;

	// 根元件只當位置用（= 桌面上的 TablePoint），碗和杯子掛在下面，替代品的縮放才不會影響到彼此
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);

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

	// 髒咖啡杯：放在碗右邊 20 cm（跟上菜點的咖啡同一個位置），客人有點咖啡才顯示
	CupMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CupMesh"));
	CupMesh->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> CupModel(TEXT("/Game/Art/Props/SM_DirtyCoffeeCup.SM_DirtyCoffeeCup"));
	if (CupModel.Succeeded())
	{
		CupMesh->SetStaticMesh(CupModel.Get());
		CupMesh->SetRelativeLocation(FVector(0.f, 20.f, 0.f));
	}
	else
	{
		// 找不到模型：細圓柱替代品（直徑 8 cm、高 10 cm，圓柱的軸心在中間所以抬高 5 cm）
		static ConstructorHelpers::FObjectFinderOptional<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		if (Cylinder.Succeeded())
		{
			CupMesh->SetStaticMesh(Cylinder.Get());
		}
		CupMesh->SetRelativeLocation(FVector(0.f, 20.f, 5.f));
		CupMesh->SetRelativeScale3D(FVector(0.08f, 0.08f, 0.1f));
	}
	CupMesh->SetCollisionProfileName(TEXT("BlockAllDynamic")); // 指杯子也能拿起整組
	CupMesh->SetVisibility(false);
	CupMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADirtyBowl::SetWithCup(bool bInWithCup)
{
	bWithCup = bInWithCup;
	CupMesh->SetVisibility(bWithCup);
	CupMesh->SetCollisionEnabled(bWithCup ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

FText ADirtyBowl::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (!CanInteract_Implementation(InteractingPawn, HeldItem))
	{
		return FText::GetEmpty();
	}
	return bWithCup ? LOCTEXT("PickUpWithCup", "拿起髒碗和杯子") : LOCTEXT("PickUp", "拿起髒碗");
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
