#include "Core/RestaurantItemComponent.h"

#include "GameFramework/Actor.h"

URestaurantItemComponent::URestaurantItemComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void URestaurantItemComponent::SetItem(ERestaurantItem NewItem)
{
	if (NewItem == Item)
	{
		return;
	}
	const ERestaurantItem OldItem = Item;
	Item = NewItem;
	OnItemChanged.Broadcast(NewItem, OldItem);
}

URestaurantItemComponent* URestaurantItemComponent::FindItemComponent(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<URestaurantItemComponent>() : nullptr;
}

ERestaurantItem URestaurantItemComponent::GetItemOfActor(const AActor* Actor)
{
	const URestaurantItemComponent* Component = FindItemComponent(Actor);
	return Component ? Component->GetItem() : ERestaurantItem::None;
}
