#include "Core/RestaurantRecipeLibrary.h"

namespace
{
	TArray<FRestaurantRecipe> MakeRecipes()
	{
		using E = ERestaurantItem;
		auto Make = [](E Dish, std::initializer_list<E> In)
		{
			FRestaurantRecipe R;
			R.Dish = Dish;
			R.Ingredients = TArray<E>(In);
			return R;
		};

		return {
			Make(E::EggFriedRice,     { E::Egg, E::ChoppedScallion, E::Rice }),
			Make(E::BeefBrisketRice,  { E::Meat, E::Sauce, E::Rice }),
			Make(E::SauceStirFryMeat, { E::ChoppedScallion, E::Meat, E::Sauce }),
			Make(E::Salad,            { E::WashedVegetable, E::Sauce }),
		};
	}

	bool SameMultiset(TArray<ERestaurantItem> A, TArray<ERestaurantItem> B)
	{
		if (A.Num() != B.Num())
		{
			return false;
		}
		A.Sort();
		B.Sort();
		return A == B;
	}

	const TArray<FRestaurantRecipe>& Recipes()
	{
		static const TArray<FRestaurantRecipe> All = MakeRecipes();
		return All;
	}
}

TArray<FRestaurantRecipe> URestaurantRecipeLibrary::GetAllRecipes()
{
	return Recipes();
}

ERestaurantItem URestaurantRecipeLibrary::FindDish(const TArray<ERestaurantItem>& Ingredients)
{
	for (const FRestaurantRecipe& Recipe : Recipes())
	{
		if (SameMultiset(Recipe.Ingredients, Ingredients))
		{
			return Recipe.Dish;
		}
	}
	return ERestaurantItem::None;
}

bool URestaurantRecipeLibrary::CanPlaceInAssembly(ERestaurantItem Item)
{
	switch (Item)
	{
	case ERestaurantItem::Egg:
	case ERestaurantItem::Rice:
	case ERestaurantItem::Meat:
	case ERestaurantItem::Sauce:
	case ERestaurantItem::ChoppedScallion:
	case ERestaurantItem::WashedVegetable:
		return true;
	default:
		return false;
	}
}

ERestaurantItem URestaurantRecipeLibrary::GetChoppedResult(ERestaurantItem Item)
{
	return Item == ERestaurantItem::Scallion ? ERestaurantItem::ChoppedScallion : ERestaurantItem::None;
}

ERestaurantItem URestaurantRecipeLibrary::GetWashedResult(ERestaurantItem Item)
{
	switch (Item)
	{
	case ERestaurantItem::Vegetable: return ERestaurantItem::WashedVegetable;
	case ERestaurantItem::DirtyBowl: return ERestaurantItem::CleanBowl; // 已不使用（#31）：水槽不收碗，neil 的 FoodProcessorStation 會先擋掉
	default:                         return ERestaurantItem::None;
	}
}

bool URestaurantRecipeLibrary::IsDish(ERestaurantItem Item)
{
	for (const FRestaurantRecipe& Recipe : Recipes())
	{
		if (Recipe.Dish == Item)
		{
			return true;
		}
	}
	return false;
}
