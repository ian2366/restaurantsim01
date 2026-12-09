#include "Core/RestaurantGazeButtonComponent.h"

#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "GameFramework/Pawn.h"

#define LOCTEXT_NAMESPACE "RestaurantGazeButton"

URestaurantGazeButtonComponent::URestaurantGazeButtonComponent()
{
	InitBoxExtent(FVector(10.f, 10.f, 10.f));
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SetGenerateOverlapEvents(false);
	SetHiddenInGame(true);
	ShapeColor = FColor(0, 200, 255);
}

bool URestaurantGazeButtonComponent::CanGaze_Implementation(APawn* Viewer) const
{
	if (!bGazeEnabled)
	{
		return false;
	}
	if (GiveItem != ERestaurantItem::None && Viewer)
	{
		// 物品欄滿了就不能拿
		const URestaurantInventoryComponent* Inventory = Viewer->FindComponentByClass<URestaurantInventoryComponent>();
		return Inventory && !Inventory->IsFull();
	}
	return true;
}

float URestaurantGazeButtonComponent::GetGazeDwellTime_Implementation() const
{
	return DwellTime;
}

FText URestaurantGazeButtonComponent::GetGazeText_Implementation(APawn* Viewer) const
{
	if (!GazeText.IsEmpty() || GiveItem == ERestaurantItem::None)
	{
		return GazeText;
	}
	return FText::Format(LOCTEXT("Take", "拿取 {0}"),
		StaticEnum<ERestaurantItem>()->GetDisplayNameTextByValue(static_cast<int64>(GiveItem)));
}

void URestaurantGazeButtonComponent::OnGazeBegin_Implementation(APawn* Viewer)
{
	OnGazeBeginEvent.Broadcast(Viewer);
}

void URestaurantGazeButtonComponent::OnGazeEnd_Implementation(APawn* Viewer)
{
	OnGazeEndEvent.Broadcast(Viewer);
}

void URestaurantGazeButtonComponent::OnGazeTriggered_Implementation(APawn* Viewer)
{
	if (GiveItem != ERestaurantItem::None && Viewer)
	{
		if (URestaurantInventoryComponent* Inventory = Viewer->FindComponentByClass<URestaurantInventoryComponent>())
		{
			Inventory->AddItem(GiveItem);
		}
	}
	OnGazeTriggeredEvent.Broadcast(Viewer);
}

FText URestaurantGazeButtonComponent::GetInteractionText_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const
{
	return IRestaurantGazeTarget::Execute_GetGazeText(this, Instigator);
}

bool URestaurantGazeButtonComponent::CanInteract_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const
{
	return bAllowPointer && IRestaurantGazeTarget::Execute_CanGaze(this, Instigator);
}

ERestaurantItem URestaurantGazeButtonComponent::Interact_Implementation(APawn* Instigator, ERestaurantItem HeldItem)
{
	// 正在看著這顆按鈕的話，這次凝視就不要再觸發一次
	if (Instigator)
	{
		if (URestaurantGazeComponent* Gaze = Instigator->FindComponentByClass<URestaurantGazeComponent>())
		{
			Gaze->MarkTriggered(this);
		}
	}
	// 走跟看滿一樣的路（子類別的回饋、Give Item、On Gaze Triggered 事件都會跑）
	IRestaurantGazeTarget::Execute_OnGazeTriggered(this, Instigator);
	// Give Item 已經用 AddItem 放進空格了，手上選中的那格不變
	return HeldItem;
}

#undef LOCTEXT_NAMESPACE
