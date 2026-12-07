// 配方查詢（組長維護）。內容照 docs/PLAN.md「菜色」表。

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantRecipeLibrary.generated.h"

UCLASS()
class RESTAURANTSIM01_API URestaurantRecipeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 全部 4 道菜的配方 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Recipe")
	static TArray<FRestaurantRecipe> GetAllRecipes();

	/** 組裝區用：放進去的食材剛好符合某道菜（順序不拘）就回傳那道菜，否則回傳 None */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Recipe")
	static ERestaurantItem FindDish(const TArray<ERestaurantItem>& Ingredients);

	/** 這個食材能不能直接放進組裝區（蔥、菜要先前處理） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Recipe")
	static bool CanPlaceInAssembly(ERestaurantItem Item);

	/** 前處理結果：蔥 → 蔥末（砧板）；菜 → 洗過的菜、髒碗 → 乾淨的碗（水槽）；不能處理則回傳 None */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Recipe")
	static ERestaurantItem GetChoppedResult(ERestaurantItem Item);

	UFUNCTION(BlueprintPure, Category = "Restaurant|Recipe")
	static ERestaurantItem GetWashedResult(ERestaurantItem Item);

	/** 是不是菜色（客人會點的 4 道菜） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Recipe")
	static bool IsDish(ERestaurantItem Item);
};
