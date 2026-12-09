// kuoyc：牆上的配方圖（#33 B：achen 決定在牆上放一張圖，列出所有菜和食材）。由 ARestaurantRecipeBoardActor 顯示。
//
// 版面（像素，DesignSize 1600×900，牆上 160×90 cm）：
//   配方表                      食材放進組裝區 → 空手拿走 → 對客人上菜
//   [圖] 蛋炒飯   ＝  [蛋]  ＋  [蔥末]      ＋  [飯]
//                              蔥→砧板切
//   [圖] 牛腩飯   ＝  [肉]  ＋  [醬]        ＋  [飯]
//   ...
//
// - 內容直接讀 alex 的 URestaurantRecipeLibrary::GetAllRecipes()，配方改了這裡會跟著變。
// - 要先處理的食材（蔥末、洗過的菜）下面標「蔥→砧板切」「菜→水槽洗」，用 GetChoppedResult / GetWashedResult 反查。
// - 字的大小以 HTC Vive 初代（每度約 10 像素）在 2.7 公尺外（站在櫃台看廚房後牆）為準：菜名約 1.3°。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/RestaurantTypes.h"
#include "RecipeBoardWidget.generated.h"

class UHorizontalBox;
class UVerticalBox;

UCLASS()
class RESTAURANTSIM01_API URecipeBoardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static const FVector2D DesignSize;

	/** 要先處理才能放進組裝區的食材，回傳「蔥→砧板切」這類說明；不用處理回傳空字串 */
	static FText GetPrepHint(ERestaurantItem Ingredient);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();
	void AddRecipeRow(UVerticalBox* Parent, const struct FRestaurantRecipe& Recipe);
	UWidget* MakeItemCell(ERestaurantItem Item, float IconSize, int32 NameFontSize, bool bShowPrep);
	UWidget* MakeSymbol(const FText& Symbol);
};
