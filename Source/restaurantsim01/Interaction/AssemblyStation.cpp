#include "Interaction/AssemblyStation.h"
#include "Interaction/NeilItemVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantRecipeLibrary.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "AssemblyStation"

namespace
{
	UStaticMeshComponent* MakeDisplay(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const FVector& Location)
	{
		UStaticMeshComponent* Display = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Display->SetupAttachment(Parent);
		Display->SetRelativeLocation(Location);
		Display->SetCollisionEnabled(ECollisionEnabled::NoCollision); // 光線打到檯面本身就好
		Display->SetCastShadow(true);
		return Display;
	}
}

AAssemblyStation::AAssemblyStation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 只有菜做好「彈一下」時才 Tick

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	IngredientDisplay0 = MakeDisplay(this, Root, TEXT("IngredientDisplay0"), FVector(0.f, 25.f, 5.f));
	IngredientDisplay1 = MakeDisplay(this, Root, TEXT("IngredientDisplay1"), FVector(0.f, 0.f, 5.f));
	IngredientDisplay2 = MakeDisplay(this, Root, TEXT("IngredientDisplay2"), FVector(0.f, -25.f, 5.f));
	DishDisplay = MakeDisplay(this, Root, TEXT("DishDisplay"), FVector(0.f, 0.f, 5.f));
	// 碗掛在菜底下：一起顯示、一起彈、一起放大
	DishBowl = MakeDisplay(this, DishDisplay, TEXT("DishBowl"), FVector::ZeroVector);
	DishBowl->SetVisibility(false);
}

void AAssemblyStation::BeginPlay()
{
	Super::BeginPlay();

	DisplayBaseLocations = {
		IngredientDisplay0->GetRelativeLocation(),
		IngredientDisplay1->GetRelativeLocation(),
		IngredientDisplay2->GetRelativeLocation(),
		DishDisplay->GetRelativeLocation(),
	};
	RefreshDisplays();
}

bool AAssemblyStation::CanAccept(ERestaurantItem Item) const
{
	if (ReadyDish != ERestaurantItem::None || !URestaurantRecipeLibrary::CanPlaceInAssembly(Item))
	{
		return false;
	}

	// 放進去之後，現有食材 + Item 要還是某道菜配方的一部分
	TArray<ERestaurantItem> WouldHave = Contents;
	WouldHave.Add(Item);
	for (const FRestaurantRecipe& Recipe : URestaurantRecipeLibrary::GetAllRecipes())
	{
		TArray<ERestaurantItem> Remaining = Recipe.Ingredients;
		bool bFits = true;
		for (ERestaurantItem Have : WouldHave)
		{
			if (Remaining.RemoveSingle(Have) == 0)
			{
				bFits = false;
				break;
			}
		}
		if (bFits)
		{
			return true;
		}
	}
	return false;
}

FText AAssemblyStation::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (HeldItem == ERestaurantItem::None)
	{
		if (ReadyDish != ERestaurantItem::None)
		{
			return FText::Format(LOCTEXT("TakeDish", "拿走{0}"), UEnum::GetDisplayValueAsText(ReadyDish));
		}
		if (Contents.Num() > 0)
		{
			return FText::Format(LOCTEXT("TakeBack", "拿回{0}"), UEnum::GetDisplayValueAsText(Contents.Last()));
		}
		return FText::GetEmpty();
	}
	return CanAccept(HeldItem)
		? FText::Format(LOCTEXT("Put", "放入{0}"), UEnum::GetDisplayValueAsText(HeldItem))
		: FText::GetEmpty();
}

bool AAssemblyStation::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (HeldItem == ERestaurantItem::None)
	{
		return ReadyDish != ERestaurantItem::None || Contents.Num() > 0;
	}
	return CanAccept(HeldItem);
}

ERestaurantItem AAssemblyStation::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	// 空手：先拿菜，沒有菜就拿回最後放的食材
	if (HeldItem == ERestaurantItem::None)
	{
		ERestaurantItem Taken = ERestaurantItem::None;
		if (ReadyDish != ERestaurantItem::None)
		{
			Taken = ReadyDish;
			ReadyDish = ERestaurantItem::None;
		}
		else if (Contents.Num() > 0)
		{
			Taken = Contents.Pop();
		}
		RefreshDisplays();
		OnContentsChanged();
		return Taken;
	}

	if (!CanAccept(HeldItem))
	{
		return HeldItem;
	}

	Contents.Add(HeldItem);
	const ERestaurantItem Dish = URestaurantRecipeLibrary::FindDish(Contents);
	if (Dish != ERestaurantItem::None)
	{
		Contents.Reset();
		ReadyDish = Dish;
		PopTimeLeft = DishPopDuration;
		SetActorTickEnabled(true);
		UE_LOG(LogTemp, Log, TEXT("[Neil] %s: assembled %s"), *GetActorNameOrLabel(),
			*StaticEnum<ERestaurantItem>()->GetNameStringByValue(static_cast<int64>(Dish)));
	}
	RefreshDisplays();
	OnContentsChanged();
	if (Dish != ERestaurantItem::None)
	{
		OnDishAssembled(Dish);
	}
	return ERestaurantItem::None; // 放進去了，手上空了
}

void AAssemblyStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	PopTimeLeft = FMath::Max(PopTimeLeft - DeltaSeconds, 0.f);
	const float T = 1.f - PopTimeLeft / DishPopDuration;      // 0 → 1
	const float Pop = 1.f + 0.35f * FMath::Sin(T * PI);        // 1 → 1.35 → 1
	DishDisplay->SetRelativeScale3D(DishBaseScale * Pop);

	if (PopTimeLeft <= 0.f)
	{
		DishDisplay->SetRelativeScale3D(DishBaseScale);
		SetActorTickEnabled(false);
	}
}

void AAssemblyStation::RefreshDisplays()
{
	if (DisplayBaseLocations.Num() < 4)
	{
		return; // 還沒 BeginPlay
	}

	UStaticMeshComponent* Slots[] = { IngredientDisplay0, IngredientDisplay1, IngredientDisplay2 };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Slots); ++i)
	{
		ShowItem(Slots[i], Contents.IsValidIndex(i) ? Contents[i] : ERestaurantItem::None, DisplayBaseLocations[i]);
	}
	ShowItem(DishDisplay, ReadyDish, DisplayBaseLocations[3]);
	DishBaseScale = DishDisplay->GetRelativeScale3D();
}

void AAssemblyStation::ShowItem(UStaticMeshComponent* Display, ERestaurantItem Item, const FVector& BaseLocation)
{
	const FRestaurantItemLook* Look = Item != ERestaurantItem::None ? ItemLooks.Find(Item) : nullptr;
	if (!Look || !Look->Mesh)
	{
		Display->SetVisibility(false, /*bPropagateToChildren*/ true);
		return;
	}
	// 洗過的菜不用 rayyo 帶水珠的模型（像蟲），改用菜的模型＋鮮豔光澤的 Overlay
	UMaterialInterface* Overlay = UNeilItemVisuals::CreateItemOverlay(Item, Display);
	Display->SetStaticMesh(Overlay ? UNeilItemVisuals::GetItemMesh(Item) : Look->Mesh.Get());
	Display->SetOverlayMaterial(Overlay);
	Display->SetRelativeLocation(BaseLocation + Look->Offset);
	Display->SetRelativeScale3D(Look->Scale);
	// 換模型時先清掉上一個物品的材質，再套這個物品的
	Display->EmptyOverrideMaterials();
	if (Look->Material)
	{
		for (int32 Index = 0; Index < Display->GetNumMaterials(); ++Index)
		{
			Display->SetMaterial(Index, Look->Material);
		}
	}
	Display->SetVisibility(true, /*bPropagateToChildren*/ true);
}

#undef LOCTEXT_NAMESPACE
