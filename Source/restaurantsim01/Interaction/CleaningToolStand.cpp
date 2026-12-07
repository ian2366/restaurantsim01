#include "Interaction/CleaningToolStand.h"

#include "Components/SceneComponent.h"

#define LOCTEXT_NAMESPACE "CleaningToolStand"

namespace
{
	const FName TagTool(TEXT("Tool"));
}

ACleaningToolStand::ACleaningToolStand()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void ACleaningToolStand::BeginPlay()
{
	Super::BeginPlay();
	bHasTool = bStartWithTool;
	RefreshToolVisibility();
}

FText ACleaningToolStand::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (bHasTool && HeldItem == ERestaurantItem::None)
	{
		return LOCTEXT("Take", "拿打掃用具");
	}
	if (!bHasTool && HeldItem == ERestaurantItem::CleaningTool)
	{
		return LOCTEXT("Return", "放回打掃用具");
	}
	return FText::GetEmpty();
}

bool ACleaningToolStand::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	return (bHasTool && HeldItem == ERestaurantItem::None)
		|| (!bHasTool && HeldItem == ERestaurantItem::CleaningTool);
}

ERestaurantItem ACleaningToolStand::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	if (!CanInteract_Implementation(InteractingPawn, HeldItem))
	{
		return HeldItem;
	}
	bHasTool = !bHasTool;
	RefreshToolVisibility();
	return bHasTool ? ERestaurantItem::None : ERestaurantItem::CleaningTool;
}

void ACleaningToolStand::RefreshToolVisibility()
{
	TArray<USceneComponent*> Components;
	GetComponents<USceneComponent>(Components);
	for (USceneComponent* Comp : Components)
	{
		if (Comp->ComponentHasTag(TagTool))
		{
			Comp->SetVisibility(bHasTool, /*bPropagateToChildren*/ true);
		}
	}
}

#undef LOCTEXT_NAMESPACE
