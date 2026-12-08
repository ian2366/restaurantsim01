#include "Interaction/FoodProcessorStation.h"

#include "Components/SceneComponent.h"
#include "Core/RestaurantRecipeLibrary.h"

#define LOCTEXT_NAMESPACE "FoodProcessorStation"

namespace
{
	const FName TagActionAnim(TEXT("ActionAnim"));
	const FName TagDuringAction(TEXT("DuringAction"));
	const FString WhilePrefix(TEXT("While_"));

	FString ItemKey(ERestaurantItem Item)
	{
		return StaticEnum<ERestaurantItem>()->GetNameStringByValue(static_cast<int64>(Item));
	}
}

AFoodProcessorStation::AFoodProcessorStation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 只有動畫播放時才 Tick

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AFoodProcessorStation::BeginPlay()
{
	Super::BeginPlay();

	TArray<USceneComponent*> Components;
	GetComponents<USceneComponent>(Components);
	for (USceneComponent* Comp : Components)
	{
		if (Comp->ComponentHasTag(TagActionAnim))
		{
			AnimComponents.Add(Comp);
			AnimBaseTransforms.Add(Comp->GetRelativeTransform());
		}
		if (Comp->ComponentHasTag(TagDuringAction))
		{
			DuringActionComponents.Add(Comp);
			Comp->SetVisibility(false, /*bPropagateToChildren*/ true);
		}
	}
	RefreshWhileVisibility();
}

ERestaurantItem AFoodProcessorStation::GetResultFor(ERestaurantItem Item) const
{
	return Kind == EFoodProcessKind::Chop
		? URestaurantRecipeLibrary::GetChoppedResult(Item)
		: URestaurantRecipeLibrary::GetWashedResult(Item);
}

FText AFoodProcessorStation::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (GetResultFor(HeldItem) == ERestaurantItem::None)
	{
		return FText::GetEmpty();
	}
	const FText ItemName = UEnum::GetDisplayValueAsText(HeldItem);
	const FText Verb = Kind == EFoodProcessKind::Chop ? LOCTEXT("Chop", "切") : LOCTEXT("Wash", "洗");
	if (ActionsRequired <= 1)
	{
		return FText::Format(LOCTEXT("OneStep", "{0}{1}"), Verb, ItemName);
	}
	const int32 Done = HeldItem == InProgressItem ? Progress : 0;
	return FText::Format(LOCTEXT("MultiStep", "{0}{1}（{2}/{3}）"), Verb, ItemName, Done + 1, ActionsRequired);
}

bool AFoodProcessorStation::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	return GetResultFor(HeldItem) != ERestaurantItem::None;
}

ERestaurantItem AFoodProcessorStation::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	const ERestaurantItem Result = GetResultFor(HeldItem);
	if (Result == ERestaurantItem::None)
	{
		return HeldItem;
	}

	// 換了別的東西：進度從頭算
	if (HeldItem != InProgressItem)
	{
		InProgressItem = HeldItem;
		Progress = 0;
	}

	++Progress;
	PlayActionAnim();

	if (Progress < ActionsRequired)
	{
		RefreshWhileVisibility();
		OnActionPerformed(HeldItem, Progress, ActionsRequired);
		return HeldItem; // 還沒好，手上的東西不變
	}

	InProgressItem = ERestaurantItem::None;
	Progress = 0;
	RefreshWhileVisibility();
	UE_LOG(LogTemp, Log, TEXT("[Neil] %s: %s -> %s"), *GetActorNameOrLabel(), *ItemKey(HeldItem), *ItemKey(Result));
	OnProcessed(HeldItem, Result);
	return Result;
}

void AFoodProcessorStation::PlayActionAnim()
{
	AnimTimeLeft = ActionAnimDuration;
	for (USceneComponent* Comp : DuringActionComponents)
	{
		if (Comp)
		{
			Comp->SetVisibility(true, true);
		}
	}
	SetActorTickEnabled(true);
}

void AFoodProcessorStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AnimTimeLeft = FMath::Max(AnimTimeLeft - DeltaSeconds, 0.f);
	const float T = 1.f - AnimTimeLeft / ActionAnimDuration;   // 0 → 1
	ApplyAnim(FMath::Sin(T * PI));                                // 0 → 1 → 0

	if (AnimTimeLeft <= 0.f)
	{
		ApplyAnim(0.f);
		for (USceneComponent* Comp : DuringActionComponents)
		{
			if (Comp)
			{
				Comp->SetVisibility(false, true);
			}
		}
		SetActorTickEnabled(false);
	}
}

void AFoodProcessorStation::ApplyAnim(float Alpha)
{
	for (int32 i = 0; i < AnimComponents.Num(); ++i)
	{
		if (USceneComponent* Comp = AnimComponents[i])
		{
			const FTransform& Base = AnimBaseTransforms[i];
			Comp->SetRelativeLocationAndRotation(
				Base.GetLocation() + ActionAnimOffset * Alpha,
				(Base.Rotator() + ActionAnimRotation * Alpha));
		}
	}
}

void AFoodProcessorStation::RefreshWhileVisibility()
{
	const FString Wanted = InProgressItem == ERestaurantItem::None ? FString() : WhilePrefix + ItemKey(InProgressItem);

	TArray<USceneComponent*> Components;
	GetComponents<USceneComponent>(Components);
	for (USceneComponent* Comp : Components)
	{
		for (const FName& Tag : Comp->ComponentTags)
		{
			const FString TagString = Tag.ToString();
			if (TagString.StartsWith(WhilePrefix))
			{
				Comp->SetVisibility(!Wanted.IsEmpty() && TagString == Wanted, true);
				break;
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
