#include "Core/RestaurantHeldItemComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantDesktopModeComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantRecipeLibrary.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Interaction/BloodStain.h"
#include "Interaction/NeilItemVisuals.h"

URestaurantHeldItemComponent::URestaurantHeldItemComponent()
{
	// 只用來檢查 VR 有沒有晚一點才開（VR Preview 可能比 BeginPlay 晚開立體畫面），不用每幀
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.5f;

	RotationOverrides.Add(ERestaurantItem::CleaningTool, FRotator(-25.f, 0.f, 0.f));
	BowlMeshAsset = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Art/Props/SM_CleanBowl.SM_CleanBowl")));
}

void URestaurantHeldItemComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	HeldMesh = NewObject<UStaticMeshComponent>(Owner, TEXT("RestaurantHeldItemMesh"));
	HeldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); // 不擋光線、出拳、凝視
	HeldMesh->SetGenerateOverlapEvents(false);
	HeldMesh->SetCastShadow(false);
	HeldMesh->SetVisibility(false);
	HeldMesh->SetupAttachment(Owner->GetRootComponent());
	HeldMesh->RegisterComponent();

	// 菜下面的碗：掛在菜底下、跟菜同一個原點（rayyo 的菜和碗軸心都在底部，上菜點也是這樣疊），一起縮放
	BowlMesh = BowlMeshAsset.LoadSynchronous();
	HeldBowl = NewObject<UStaticMeshComponent>(Owner, TEXT("RestaurantHeldItemBowl"));
	HeldBowl->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeldBowl->SetGenerateOverlapEvents(false);
	HeldBowl->SetCastShadow(false);
	HeldBowl->SetVisibility(false);
	HeldBowl->SetupAttachment(HeldMesh);
	HeldBowl->RegisterComponent();

	Inventory = Owner->FindComponentByClass<URestaurantInventoryComponent>();
	if (Inventory)
	{
		Inventory->OnInventoryChanged.AddDynamic(this, &URestaurantHeldItemComponent::HandleInventoryChanged);
		Inventory->OnSelectedSlotChanged.AddDynamic(this, &URestaurantHeldItemComponent::HandleSelectedSlotChanged);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("RestaurantHeldItem: %s has no inventory, held item disabled"), *Owner->GetName());
	}

	UpdateAttachment();
	Refresh();
}

void URestaurantHeldItemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &URestaurantHeldItemComponent::HandleInventoryChanged);
		Inventory->OnSelectedSlotChanged.RemoveDynamic(this, &URestaurantHeldItemComponent::HandleSelectedSlotChanged);
	}
	if (HeldBowl)
	{
		HeldBowl->DestroyComponent();
		HeldBowl = nullptr;
	}
	if (HeldMesh)
	{
		HeldMesh->DestroyComponent();
		HeldMesh = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void URestaurantHeldItemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (UpdateAttachment())
	{
		// 換了掛載位置（例如 VR 晚一點才開），位置和角度要重算
		DisplayedItem = ERestaurantItem::None;
		Refresh();
	}

	// 拿著拖把時常常檢查（拖地動畫一開始就要藏），其他時候 0.5 秒檢查一次 VR 就好
	const bool bHoldingMop = DisplayedItem == ERestaurantItem::CleaningTool;
	SetComponentTickInterval(bHoldingMop ? 0.05f : 0.5f);
	SetHiddenWhileMopping(bHoldingMop && IsAnyStainMopping());
}

bool URestaurantHeldItemComponent::IsAnyStainMopping() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ABloodStain> It(World); It; ++It)
	{
		if (It->IsMopping())
		{
			return true;
		}
	}
	return false;
}

void URestaurantHeldItemComponent::SetHiddenWhileMopping(bool bHidden)
{
	if (bHiddenWhileMopping == bHidden)
	{
		return;
	}
	bHiddenWhileMopping = bHidden;
	UpdateVisibility();
}

void URestaurantHeldItemComponent::UpdateVisibility()
{
	if (!HeldMesh)
	{
		return;
	}
	const bool bHasModel = DisplayedItem != ERestaurantItem::None && HeldMesh->GetStaticMesh() != nullptr;
	const bool bShow = bHasModel && !(bHiddenWhileMopping && DisplayedItem == ERestaurantItem::CleaningTool);
	HeldMesh->SetVisibility(bShow, /*bPropagateToChildren=*/false);
	if (HeldBowl)
	{
		HeldBowl->SetVisibility(bShow && HeldBowl->GetStaticMesh() != nullptr);
	}
}

void URestaurantHeldItemComponent::HandleInventoryChanged()
{
	Refresh();
}

void URestaurantHeldItemComponent::HandleSelectedSlotChanged(int32 SelectedSlot)
{
	Refresh();
}

float URestaurantHeldItemComponent::GetSizeForItem(ERestaurantItem Item) const
{
	if (const float* Override = SizeOverrides.Find(Item))
	{
		return *Override;
	}
	if (Item == ERestaurantItem::CleaningTool)
	{
		return CleaningToolSize;
	}
	if (URestaurantRecipeLibrary::IsDish(Item))
	{
		return DishSize;
	}
	return IngredientSize;
}

USceneComponent* URestaurantHeldItemComponent::FindRightHand() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}
	TArray<USceneComponent*> SceneComponents;
	Owner->GetComponents(SceneComponents);
	for (USceneComponent* Component : SceneComponents)
	{
		if (Component && Component->GetFName() == RightHandComponentName)
		{
			return Component;
		}
	}
	return nullptr;
}

bool URestaurantHeldItemComponent::UpdateAttachment()
{
	if (!HeldMesh || !GetOwner())
	{
		return false;
	}

	USceneComponent* Parent = nullptr;
	bool bHand = false;
	if (URestaurantDesktopModeComponent::IsVRActive())
	{
		Parent = FindRightHand();
		bHand = Parent != nullptr;
		if (!Parent)
		{
			UE_LOG(LogTemp, Warning, TEXT("RestaurantHeldItem: %s has no %s, held item uses the camera"),
				*GetOwner()->GetName(), *RightHandComponentName.ToString());
		}
	}
	if (!Parent)
	{
		Parent = GetOwner()->FindComponentByClass<UCameraComponent>();
	}
	if (!Parent || (Parent == AttachedParent.Get() && bHand == bAttachedToHand))
	{
		return false;
	}

	HeldMesh->AttachToComponent(Parent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	AttachedParent = Parent;
	bAttachedToHand = bHand;
	return true;
}

void URestaurantHeldItemComponent::Refresh()
{
	if (!HeldMesh)
	{
		return;
	}

	const ERestaurantItem Item = Inventory ? Inventory->GetSelectedItem() : ERestaurantItem::None;
	if (Item == DisplayedItem && (Item == ERestaurantItem::None || HeldMesh->GetStaticMesh() != nullptr))
	{
		return;
	}
	DisplayedItem = Item;
	if (HeldBowl)
	{
		HeldBowl->SetStaticMesh(nullptr);
	}

	if (Item == ERestaurantItem::None || !UNeilItemVisuals::ApplyItemMesh(HeldMesh, Item, GetSizeForItem(Item)))
	{
		HeldMesh->SetStaticMesh(nullptr);
		UpdateVisibility();
		return;
	}

	// 做好的菜：放進碗裡，菜和碗合起來縮放到 DishSize（碗比菜大，只照菜縮放的話碗會太大）
	FBox Bounds = HeldMesh->GetStaticMesh()->GetBoundingBox();
	if (URestaurantRecipeLibrary::IsDish(Item) && BowlMesh && HeldBowl)
	{
		HeldBowl->SetStaticMesh(BowlMesh);
		HeldBowl->SetRelativeTransform(FTransform::Identity);
		Bounds += BowlMesh->GetBoundingBox();
		const float Longest = Bounds.GetSize().GetMax();
		if (Longest > KINDA_SMALL_NUMBER)
		{
			HeldMesh->SetRelativeScale3D(FVector(GetSizeForItem(Item) / Longest));
		}
	}
	UpdateVisibility();

	// ApplyItemMesh 已經設好縮放；模型的軸心不一定在中間（rayyo 的模型多半在底部），改成模型中心對準手
	const FVector Offset = bAttachedToHand ? HandOffset : DesktopOffset;
	FRotator Rotation = bAttachedToHand ? HandRotation : DesktopRotation;
	if (const FRotator* Extra = RotationOverrides.Find(Item))
	{
		Rotation = (FQuat(Rotation) * FQuat(*Extra)).Rotator();
	}
	const FVector Center = Bounds.GetCenter() * HeldMesh->GetRelativeScale3D();
	HeldMesh->SetRelativeLocationAndRotation(Offset - Rotation.RotateVector(Center), Rotation);
}
