#include "Core/RestaurantInteractable.h"

FText IRestaurantInteractable::GetInteractionText_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const
{
	return FText::GetEmpty();
}

bool IRestaurantInteractable::CanInteract_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const
{
	return true;
}

ERestaurantItem IRestaurantInteractable::Interact_Implementation(APawn* Instigator, ERestaurantItem HeldItem)
{
	return HeldItem;
}
