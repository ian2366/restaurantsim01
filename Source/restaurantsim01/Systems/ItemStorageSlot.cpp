#include "Systems/ItemStorageSlot.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Misc/PackageName.h"
#include "Core/RestaurantRecipeLibrary.h"
#include "Interaction/NeilItemVisuals.h"
#include "Systems/ItemNameLibrary.h"

#define LOCTEXT_NAMESPACE "ItemStorageSlot"

AItemStorageSlot::AItemStorageSlot()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 光線點得到的範圍：一格大約 30 x 30 cm，從檯面往上 20 cm
	HitBox = CreateDefaultSubobject<UBoxComponent>(TEXT("HitBox"));
	HitBox->SetupAttachment(Root);
	HitBox->SetBoxExtent(FVector(15.f, 15.f, 10.f));
	HitBox->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
	HitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitBox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // alex 的手把光線用 Visibility
	HitBox->SetCanEverAffectNavigation(false);

	Tray = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tray"));
	Tray->SetupAttachment(Root);
	Tray->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tray->SetCanEverAffectNavigation(false);
	TrayMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Art/Kitchen/SM_Tray.SM_Tray")));

	ItemDisplay = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemDisplay"));
	ItemDisplay->SetupAttachment(Root);
	ItemDisplay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ItemDisplay->SetCanEverAffectNavigation(false);
	ItemDisplay->SetVisibility(false);

	BowlDisplay = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BowlDisplay"));
	BowlDisplay->SetupAttachment(ItemDisplay);
	BowlDisplay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BowlDisplay->SetCanEverAffectNavigation(false);
	BowlDisplay->SetVisibility(false);
	BowlMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Art/Props/SM_CleanBowl.SM_CleanBowl")));
}

void AItemStorageSlot::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyTrayMesh(); // 編輯器裡擺的時候就看得到托盤
}

void AItemStorageSlot::BeginPlay()
{
	Super::BeginPlay();
	ApplyTrayMesh();
	UpdateDisplay();
}

void AItemStorageSlot::ApplyTrayMesh()
{
	// rayyo 還沒上傳 SM_Tray 時先確認檔案存在，避免 LoadObject 噴警告
	UStaticMesh* Mesh = nullptr;
	if (!TrayMeshAsset.IsNull()
		&& FPackageName::DoesPackageExist(TrayMeshAsset.ToSoftObjectPath().GetLongPackageName()))
	{
		Mesh = TrayMeshAsset.LoadSynchronous();
	}
	Tray->SetStaticMesh(Mesh);
}

float AItemStorageSlot::GetTrayTopZ() const
{
	const UStaticMesh* Mesh = Tray->GetStaticMesh();
	if (!Mesh || !Tray->IsVisible())
	{
		return 0.f;
	}
	const FBoxSphereBounds Bounds = Mesh->GetBounds().TransformBy(Tray->GetRelativeTransform());
	return Bounds.Origin.Z + Bounds.BoxExtent.Z;
}

void AItemStorageSlot::SetStoredItem(ERestaurantItem Item)
{
	if (StoredItem == Item)
	{
		return;
	}
	StoredItem = Item;
	UpdateDisplay();
	OnStoredItemChanged.Broadcast(this, StoredItem);
}

UStaticMesh* AItemStorageSlot::LoadBowlMesh() const
{
	if (BowlMeshAsset.IsNull()
		|| !FPackageName::DoesPackageExist(BowlMeshAsset.ToSoftObjectPath().GetLongPackageName()))
	{
		return nullptr;
	}
	return BowlMeshAsset.LoadSynchronous();
}

void AItemStorageSlot::UpdateDisplay()
{
	BowlDisplay->SetStaticMesh(nullptr);
	BowlDisplay->SetVisibility(false);

	if (IsEmpty() || !UNeilItemVisuals::ApplyItemMesh(ItemDisplay, StoredItem, ItemMaxSize))
	{
		ItemDisplay->SetStaticMesh(nullptr);
		ItemDisplay->SetVisibility(false);
		return;
	}

	// ApplyItemMesh 會連子元件一起設成看得見，所以碗要在它之後再決定顯示或隱藏
	BowlDisplay->SetVisibility(false);

	// 菜和碗疊在一起的範圍（模型空間）。不是菜就只有物品自己
	FBox LocalBox = ItemDisplay->GetStaticMesh()->GetBoundingBox();
	UStaticMesh* Bowl = URestaurantRecipeLibrary::IsDish(StoredItem) ? LoadBowlMesh() : nullptr;
	if (Bowl)
	{
		// 菜的模型軸心在碗底，跟上菜點一樣兩個都放在原點；菜＋碗合起來縮放到 ItemMaxSize（碗比菜大）
		BowlDisplay->SetStaticMesh(Bowl);
		BowlDisplay->SetRelativeTransform(FTransform::Identity);
		BowlDisplay->SetVisibility(true);
		LocalBox += Bowl->GetBoundingBox();
		const double Longest = LocalBox.GetSize().GetMax();
		if (Longest > UE_KINDA_SMALL_NUMBER)
		{
			ItemDisplay->SetRelativeScale3D(FVector(ItemMaxSize / Longest));
		}
	}

	// 模型的原點不一定在底部：用邊界框把底部放在托盤上（沒有托盤就是檯面），水平置中
	const FBox Box = LocalBox.TransformBy(FTransform(ItemDisplay->GetRelativeRotation(), FVector::ZeroVector, ItemDisplay->GetRelativeScale3D()));
	const FVector Center = Box.GetCenter();
	ItemDisplay->SetRelativeLocation(FVector(-Center.X, -Center.Y, GetTrayTopZ() - Box.Min.Z));
}

FText AItemStorageSlot::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (HeldItem != ERestaurantItem::None && IsEmpty())
	{
		return FText::Format(LOCTEXT("Put", "放上 {0}"), UItemNameLibrary::GetItemDisplayName(HeldItem));
	}
	if (HeldItem == ERestaurantItem::None && !IsEmpty())
	{
		return FText::Format(LOCTEXT("Take", "拿取 {0}"), UItemNameLibrary::GetItemDisplayName(StoredItem));
	}
	return FText::GetEmpty();
}

bool AItemStorageSlot::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	// 放：手上有東西、格子空的；拿：空手、格子上有東西
	return (HeldItem != ERestaurantItem::None) == IsEmpty();
}

ERestaurantItem AItemStorageSlot::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	if (!CanInteract_Implementation(InteractingPawn, HeldItem))
	{
		return HeldItem; // 格子滿了又拿著東西、或兩邊都空：手上的東西不變
	}
	UNeilItemVisuals::Rumble(InteractingPawn, 0.3f, 0.08f);
	if (HeldItem != ERestaurantItem::None)
	{
		SetStoredItem(HeldItem); // 放上去
		return ERestaurantItem::None;
	}
	const ERestaurantItem Taken = StoredItem; // 拿走
	SetStoredItem(ERestaurantItem::None);
	return Taken;
}

#undef LOCTEXT_NAMESPACE
