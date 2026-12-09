// kuoyc：暫停選單的畫面（PLAN 6.1、第 8 節、#10）。由 ARestaurantPauseMenuActor 的 WidgetComponent 顯示。
//
// 版面（像素，DesignSize）：
//   「暫停中」
//   評分 75　剩餘 07:32　已服務 3 位
//   提示：看著按鈕選擇，或再按一次選單鍵繼續
//   [ 繼續 ]  [ 重新開始 ]  [ 離開遊戲 ]   ← 每個按鈕下面寫要看幾秒，看著時外框變亮、底部進度條填滿
//
// - 按鈕只是畫面；真正被凝視的是 Actor 上的 URestaurantGazeButtonComponent（放在 GetButtonCenter() 的位置）。
// - 字的大小以 HTC Vive 初代（每度約 10 像素）為準：1.6 公尺外按鈕文字約 1.7°、資訊約 1.3°。
// - 版面全部用 C++ 在 WidgetTree 裡產生。手動重繪：內容或按鈕狀態變動時 TickMenu() 才回傳 true。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PauseMenuWidget.generated.h"

class UBorder;
class UCanvasPanel;
class USizeBox;
class UTextBlock;

UENUM(BlueprintType)
enum class ERestaurantPauseButton : uint8
{
	Resume  UMETA(DisplayName = "Resume"),  // 繼續
	Restart UMETA(DisplayName = "Restart"), // 重新開始
	Quit    UMETA(DisplayName = "Quit"),    // 離開遊戲
};

UCLASS()
class RESTAURANTSIM01_API UPauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 ButtonCount = 3;

	/** 資訊列：評分、剩餘秒數（< 0 = 不顯示）、已服務人數 */
	void SetInfo(int32 Rating, float RemainingSeconds, int32 ServedCount);

	/** 每個按鈕下面的小字（例如「看 1 秒」） */
	void SetButtonHint(int32 Index, const FText& Hint);

	/** 正在看哪個按鈕（INDEX_NONE = 都沒看）和進度（0～1） */
	void SetGazeState(int32 HoveredIndex, float Progress);

	/** 每幀呼叫。回傳 true = 畫面有變，需要重繪 */
	bool TickMenu(float DeltaSeconds);

	/** 打開時呼叫：清掉按鈕狀態、播淡入 */
	void PlayOpen();

	/** 按鈕中心（像素） */
	static FVector2D GetButtonCenter(int32 Index);

	/** 按鈕大小（像素） */
	static const FVector2D ButtonSize;

	/** Widget 的設計尺寸（像素） */
	static const FVector2D DesignSize;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();
	void ApplyButtonStyles();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Background;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InfoText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ButtonFrames;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ButtonHints;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USizeBox>> ButtonFills;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ButtonFillBars;

	int32 HoveredIndex = INDEX_NONE;
	float HoverProgress = 0.f;
	float OpenRemaining = 0.f;
	bool bNeedsRedraw = true;
};
