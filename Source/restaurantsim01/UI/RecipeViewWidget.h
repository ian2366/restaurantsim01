// kuoyc：按「看配方」鍵叫出來的配方卡（PLAN 6.1、#31、#59）。由 ARestaurantRecipeViewActor 的 WidgetComponent 顯示。
//
// 版面（像素，DesignSize 1600×970）：
//   ┌──────────────────────────────────────────┐
//   │  牆上配方圖同一張（URecipeBoardWidget）       │  1600×900
//   │  4 道菜＝食材圖示＋名稱、「蔥→砧板切」…      │
//   └──────────────────────────────────────────┘
//              再按一次看配方鍵收起來                   ← 下方 70 像素的提示列
//
// - 配方內容不在這裡重寫：直接放一個 URecipeBoardWidget，配方改了牆上和這裡會一起變。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RecipeViewWidget.generated.h"

class UCanvasPanel;

UCLASS()
class RESTAURANTSIM01_API URecipeViewWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Widget 的設計尺寸（像素）：上面配方圖 1600×900 + 下面提示列 70 */
	static const FVector2D DesignSize;

	/** 打開時呼叫：播淡入 */
	void PlayOpen();

	/** 每幀呼叫。回傳 true = 畫面有變，需要重繪 */
	bool TickView(float DeltaSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	float OpenRemaining = 0.f;
	bool bNeedsRedraw = true;
};
