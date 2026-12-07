#include "Systems/ItemNameLibrary.h"

#define LOCTEXT_NAMESPACE "RestaurantItemNames"

FText UItemNameLibrary::GetItemDisplayName(ERestaurantItem Item)
{
	using E = ERestaurantItem;
	switch (Item)
	{
	case E::None:             return FText::GetEmpty();
	case E::Egg:              return LOCTEXT("Egg", "蛋");
	case E::Scallion:         return LOCTEXT("Scallion", "蔥");
	case E::Rice:             return LOCTEXT("Rice", "飯");
	case E::Meat:             return LOCTEXT("Meat", "肉");
	case E::Sauce:            return LOCTEXT("Sauce", "醬");
	case E::Vegetable:        return LOCTEXT("Vegetable", "菜");
	case E::ChoppedScallion:  return LOCTEXT("ChoppedScallion", "蔥末");
	case E::WashedVegetable:  return LOCTEXT("WashedVegetable", "洗過的菜");
	case E::Coffee:           return LOCTEXT("Coffee", "咖啡");
	case E::EggFriedRice:     return LOCTEXT("EggFriedRice", "蛋炒飯");
	case E::BeefBrisketRice:  return LOCTEXT("BeefBrisketRice", "牛腩飯");
	case E::SauceStirFryMeat: return LOCTEXT("SauceStirFryMeat", "醬炒肉");
	case E::Salad:            return LOCTEXT("Salad", "生菜沙拉");
	case E::DirtyBowl:        return LOCTEXT("DirtyBowl", "髒碗");
	case E::CleaningTool:     return LOCTEXT("CleaningTool", "打掃用具");
	case E::CleanBowl:        return LOCTEXT("CleanBowl", "乾淨的碗");
	default:
		// alex 新加的物品還沒補到這裡：先顯示英文代號
		return FText::FromString(GetItemCodeName(Item));
	}
}

FString UItemNameLibrary::GetItemCodeName(ERestaurantItem Item)
{
	return StaticEnum<ERestaurantItem>()->GetNameStringByValue(static_cast<int64>(Item));
}

#undef LOCTEXT_NAMESPACE
