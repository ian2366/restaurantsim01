// 物品的中文名稱（ian）。頭上氣泡、點餐單用；物品欄 UI 也可以用。
//
// 為什麼不直接用 ERestaurantItem 的 DisplayName？
//   UMETA(DisplayName = ...) 只存在編輯器裡，打包成 PICO 的遊戲後會變成英文的列舉名稱（EggFriedRice）。
//   所以遊戲畫面上要顯示的中文名稱統一從這裡拿。
//
// 名稱跟 alex 的 Core/RestaurantTypes.h 一致。alex 新增物品時這裡也要加，沒加到的會顯示英文名稱。
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/RestaurantTypes.h"
#include "ItemNameLibrary.generated.h"

UCLASS()
class RESTAURANTSIM01_API UItemNameLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// 物品的中文名稱，例如 EggFriedRice → 「蛋炒飯」
	UFUNCTION(BlueprintPure, Category = "Restaurant|Names")
	static FText GetItemDisplayName(ERestaurantItem Item);

	// 英文代號，例如「EggFriedRice」。除錯訊息用（畫面上的除錯字型不一定有中文）
	static FString GetItemCodeName(ERestaurantItem Item);
};
