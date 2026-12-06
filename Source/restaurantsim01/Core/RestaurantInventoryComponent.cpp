#include "Core/RestaurantInventoryComponent.h"

URestaurantInventoryComponent::URestaurantInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void URestaurantInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	EnsureSlots();
}

void URestaurantInventoryComponent::EnsureSlots()
{
	if (Slots.Num() != SlotCount)
	{
		Slots.SetNum(FMath::Max(SlotCount, 1));
	}
}

bool URestaurantInventoryComponent::AddItem(ERestaurantItem Item)
{
	if (Item == ERestaurantItem::None)
	{
		return false;
	}
	EnsureSlots();
	const int32 Index = Slots.Find(ERestaurantItem::None);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Slots[Index] = Item;
	OnInventoryChanged.Broadcast();
	return true;
}

ERestaurantItem URestaurantInventoryComponent::TakeItemAt(int32 SlotIndex)
{
	EnsureSlots();
	if (!Slots.IsValidIndex(SlotIndex) || Slots[SlotIndex] == ERestaurantItem::None)
	{
		return ERestaurantItem::None;
	}
	const ERestaurantItem Item = Slots[SlotIndex];
	Slots[SlotIndex] = ERestaurantItem::None;
	OnInventoryChanged.Broadcast();
	return Item;
}

bool URestaurantInventoryComponent::RemoveItem(ERestaurantItem Item)
{
	if (Item == ERestaurantItem::None)
	{
		return false;
	}
	const int32 Index = Slots.Find(Item);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Slots[Index] = ERestaurantItem::None;
	OnInventoryChanged.Broadcast();
	return true;
}

ERestaurantItem URestaurantInventoryComponent::GetItemAt(int32 SlotIndex) const
{
	return Slots.IsValidIndex(SlotIndex) ? Slots[SlotIndex] : ERestaurantItem::None;
}
