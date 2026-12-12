// kuoyc：按「看配方」鍵叫出來的配方畫面（PLAN 6.1、#31）。由 ARestaurantRecipeViewActor 的 WidgetComponent 顯示。
//
// 版面（像素，DesignSize 1600×1060）：
//   ┌──────────────────────────────────────────┐
//   │  牆上配方圖同一張（URecipeBoardWidget）       │  1600×900
//   │  4 道菜＝食材圖示＋名稱、「蔥→砧板切」…      │
//   └──────────────────────────────────────────┘
//     再按一次 R／右手選單鍵關閉          [ 關閉 ]   ← 下方 160 像素的按鈕列
//
// - 配方內容不在這裡重寫：直接放一個 URecipeBoardWidget，配方改了牆上和這裡會一起變。
// - 「關閉」按鈕只是畫面；真正被凝視、被右手光線指到的是 Actor 上的 URestaurantGazeButtonComponent
//   （放在 GetCloseButtonCenter() 的位置）。看著時外框變亮、底部進度條填滿，跟暫停選單一樣。
// - 字的大小：Actor 把整張放在 1.6 公尺外、100 cm 寬（0.0625 cm／像素），菜名 52 像素約 1.2°，
//   跟站在櫃台看牆上配方圖（2.7 公尺外、160 cm 寬）差不多，Vive 初代看得清楚。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RecipeViewWidget.generated.h"

class UBorder;
class UCanvasPanel;
class USizeBox;
class UTextBlock;

UCLASS()
class RESTAURANTSIM01_API URecipeViewWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Widget 的設計尺寸（像素）：上面配方圖 1600×900 + 下面按鈕列 160 */
	static const FVector2D DesignSize;

	/** 「關閉」按鈕中心、大小（像素） */
	static FVector2D GetCloseButtonCenter();
	static const FVector2D CloseButtonSize;

	/** 按鈕下面的小字（例如「看 1 秒或按扳機」） */
	void SetCloseHint(const FText& Hint);

	/** 按鈕狀態：bHovered = 正在看或光線指著；Progress = 凝視進度（0～1） */
	void SetCloseState(bool bHovered, float Progress);

	/** 打開時呼叫：清掉按鈕狀態、播淡入 */
	void PlayOpen();

	/** 每幀呼叫。回傳 true = 畫面有變，需要重繪 */
	bool TickView(float DeltaSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();
	void ApplyButtonStyle();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CloseFrame;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CloseHint;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> CloseFill;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CloseFillBar;

	bool bCloseHovered = false;
	float CloseProgress = 0.f;
	float OpenRemaining = 0.f;
	bool bNeedsRedraw = true;
};
