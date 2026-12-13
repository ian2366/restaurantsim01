#include "Core/RestaurantHeldItemComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantDesktopModeComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantRecipeLibrary.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Interaction/NeilItemVisuals.h"

URestaurantHeldItemComponent::URestaurantHeldItemComponent()
{
	// 只用來檢查 VR 有沒有晚一點才開（VR Preview 可能比 BeginPlay 晚開立體畫面），不用每幀
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.5f;

	RotationOverrides.Add(ERestaurantItem::CleaningTool, FRotator(-25.f, 0.f, 0.f));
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
	if (Item == DisplayedItem && (Item == ERestaurantItem::None || HeldMesh->IsVisible()))
	{
		return;
	}
	DisplayedItem = Item;

	if (Item == ERestaurantItem::None || !UNeilItemVisuals::ApplyItemMesh(HeldMesh, Item, GetSizeForItem(Item)))
	{
		HeldMesh->SetVisibility(false, true);
		return;
	}

	// ApplyItemMesh 已經設好縮放；模型的軸心不一定在中間（rayyo 的模型多半在底部），改成模型中心對準手
	const FVector Offset = bAttachedToHand ? HandOffset : DesktopOffset;
	FRotator Rotation = bAttachedToHand ? HandRotation : DesktopRotation;
	if (const FRotator* Extra = RotationOverrides.Find(Item))
	{
		Rotation = (FQuat(Rotation) * FQuat(*Extra)).Rotator();
	}
	const FVector Center = HeldMesh->GetStaticMesh()->GetBoundingBox().GetCenter() * HeldMesh->GetRelativeScale3D();
	HeldMesh->SetRelativeLocationAndRotation(Offset - Rotation.RotateVector(Center), Rotation);
}
