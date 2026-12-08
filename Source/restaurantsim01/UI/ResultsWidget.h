// kuoyc：結算畫面（PLAN 第 8 節、#13）。由 ARestaurantResultsActor 的 WidgetComponent 顯示。
//
// 版面（像素，DesignSize）：
//   過關「打烊囉！今天辛苦了」（綠）／失敗「餐廳倒閉了……」（紅）
//   最終評分 85（顏色跟評分條一樣：30 以下紅、31～60 黃、61 以上綠）
//   服務完成      12 位
//   等太久離開     3 位
//   給錯餐點       1 次
//   打倒客人       2 位
//   營業時間    09:12
//   [ 再玩一次 ]   [ 離開遊戲 ]   ← 下面寫要看幾秒，看著時變亮、進度條填滿
//
// - 數字打開時從 0 跳到最終值（一行接一行），比較有結算的感覺。
// - 收入（#14）還沒決定要不要做；要做的話在 Rows 加一行就好。
// - 按鈕只是畫面；真正被凝視的是 Actor 上的 URestaurantGazeButtonComponent（放在 GetButtonCenter() 的位置）。
// - 字的大小以 HTC Vive 初代（每度約 10 像素）為準：1.6 公尺外統計約 1.4°、按鈕約 1.7°。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ResultsWidget.generated.h"

class UBorder;
class UCanvasPanel;
class USizeBox;
class UTextBlock;

/** 結算畫面要顯示的數字 */
USTRUCT(BlueprintType)
struct FRestaurantResultsData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Results")
	bool bCleared = false;

	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Results")
	int32 Rating = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Results")
	int32 ServedCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Results")
	int32 RanOutCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Results")
	int32 WrongItemCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Results")
	int32 KilledCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Results")
	float ElapsedSeconds = 0.f;
};

UCLASS()
class RESTAURANTSIM01_API UResultsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 ButtonCount = 2; // 0 = 再玩一次、1 = 離開遊戲

	/** 打開：設定數字、播數字跳動的動畫 */
	void ShowResults(const FRestaurantResultsData& Data);

	void SetButtonHint(int32 Index, const FText& Hint);

	/** 正在看哪個按鈕（INDEX_NONE = 都沒看）和進度（0～1） */
	void SetGazeState(int32 HoveredIndex, float Progress);

	/** 每幀呼叫。回傳 true = 畫面有變，需要重繪 */
	bool TickResults(float DeltaSeconds);

	static FVector2D GetButtonCenter(int32 Index);
	static const FVector2D ButtonSize;
	static const FVector2D DesignSize;

	/** 每一行數字跳動的時間（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0.01"))
	float CountUpDuration = 0.5f;

	/** 每一行比上一行晚幾秒開始 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0"))
	float RowStagger = 0.18f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	struct FRow
	{
		TObjectPtr<UTextBlock> Label;
		TObjectPtr<UTextBlock> Value;
		float Target = 0.f;
		bool bTime = false;
		FText Unit;
	};

	void BuildWidgetTree();
	void ApplyButtonStyles();
	void ApplyCountUp();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RatingText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ButtonFrames;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ButtonHints;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USizeBox>> ButtonFills;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ButtonFillBars;

	// UPROPERTY 不能放在一般 struct 裡；這些 Widget 都在 WidgetTree 裡，由 WidgetTree 持有
	TArray<FRow> Rows;

	float AnimTime = 0.f;
	bool bAnimating = false;
	int32 HoveredIndex = INDEX_NONE;
	float HoverProgress = 0.f;
	bool bNeedsRedraw = true;
};
