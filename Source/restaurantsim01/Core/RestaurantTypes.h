// 共用型別（組長維護）。需要新增物品請找 alex。

#pragma once

#include "CoreMinimal.h"
#include "RestaurantTypes.generated.h"

/** 遊戲裡所有可以拿在手上、放進物品欄的東西。每個物品占一格，不可疊加。 */
UENUM(BlueprintType)
enum class ERestaurantItem : uint8
{
	None              UMETA(DisplayName = "無"),

	// 食材（冰箱拿取）
	Egg               UMETA(DisplayName = "蛋"),
	Scallion          UMETA(DisplayName = "蔥"),
	Rice              UMETA(DisplayName = "飯"),
	Meat              UMETA(DisplayName = "肉"),
	Sauce             UMETA(DisplayName = "醬"),
	Vegetable         UMETA(DisplayName = "菜"),

	// 前處理後的食材
	ChoppedScallion   UMETA(DisplayName = "蔥末"),     // 砧板：蔥 → 蔥末
	WashedVegetable   UMETA(DisplayName = "洗過的菜"), // 水槽：菜 → 洗過的菜

	// 飲料（咖啡機）
	Coffee            UMETA(DisplayName = "咖啡"),

	// 菜色（組裝區產出）
	EggFriedRice      UMETA(DisplayName = "蛋炒飯"),
	BeefBrisketRice   UMETA(DisplayName = "牛腩飯"),
	SauceStirFryMeat  UMETA(DisplayName = "醬炒肉"),
	Salad             UMETA(DisplayName = "生菜沙拉"),

	// 其他
	DirtyBowl         UMETA(DisplayName = "髒碗"),     // 已不使用（#31 刪掉碗的系統）；留著是因為不能刪中間的值
	CleaningTool      UMETA(DisplayName = "打掃用具"),
	CleanBowl         UMETA(DisplayName = "乾淨的碗"), // 已不使用（#31 刪掉碗的系統）；留著是因為不能刪中間的值

	// 新的物品一律加在最後面，不要插在中間（已存檔的資源是用數字記錄的）
};

/** 一道菜的配方。 */
USTRUCT(BlueprintType)
struct FRestaurantRecipe
{
	GENERATED_BODY()

	/** 做出來的菜 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant")
	ERestaurantItem Dish = ERestaurantItem::None;

	/** 需要放進組裝區的食材（已經前處理過的版本，例如蔥末而不是蔥） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant")
	TArray<ERestaurantItem> Ingredients;
};
