// kuoyc：餐廳評分條（PLAN 第 8 節）。
//
// - 綁 ARestaurantGameMode::OnRatingChanged(NewRating, Delta)，開始時用 GetRating() 初始化。
// - 0～100 的進度條 + 數字。顏色：30 分（含）以下紅、31～60 黃、61 以上綠。
// - 加減分時跳出「+5」「-25」浮動文字，往上飄並淡出，1 秒後消失。
//   同時有好幾個時一層一層往上疊，不會蓋到分數數字。
// - 版面全部用 C++ 在 WidgetTree 裡產生，不需要 WBP。由 ARestaurantHUDActor 的 WidgetComponent 顯示。
// - 效能：WidgetComponent 是手動重繪。ARestaurantHUDActor 每幀呼叫 TickHUD()，
//   只有分數改變或浮動文字播放中才回傳 true（要求重繪）。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RatingBarWidget.generated.h"

class ARestaurantGameMode;
class UCanvasPanel;
class UProgressBar;
class UTextBlock;

UCLASS()
class RESTAURANTSIM01_API URatingBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 更新顯示。Delta 不是 0 時跳出浮動文字。一般不用自己叫：已經綁好 GameMode 的事件 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|UI")
	void SetRating(int32 NewRating, int32 Delta);

	UFUNCTION(BlueprintPure, Category = "Restaurant|UI")
	int32 GetDisplayedRating() const { return DisplayedRating; }

	/**
	 * 由 ARestaurantHUDActor 每幀呼叫（暫停中也會呼叫）：綁定 GameMode、播放浮動文字。
	 * 回傳 true = 畫面有變，需要重繪 WidgetComponent。
	 */
	bool TickHUD(float DeltaSeconds);

	/** 浮動文字停留幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0.1"))
	float FloatingTextDuration = 1.f;

	/** 浮動文字往上飄幾個像素 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI")
	float FloatingTextRise = 20.f;

	/** Widget 的設計尺寸（像素）。上方 150 像素給浮動文字，下方 110 像素是評分面板 */
	static const FVector2D DesignSize;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();
	bool TryBindGameMode();
	void SpawnFloatingText(int32 Delta);
	bool UpdateFloatingTexts(float DeltaTime);
	int32 FindFreeLane() const;
	FLinearColor GetRatingColor(int32 Rating) const;

	UFUNCTION()
	void HandleRatingChanged(int32 NewRating, int32 Delta);

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> Bar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ValueText;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> FloatLayer;

	struct FFloatingText
	{
		TWeakObjectPtr<UTextBlock> Text;
		float Age = 0.f;
		int32 Lane = 0;
		FVector2D Start = FVector2D::ZeroVector;
	};
	TArray<FFloatingText> FloatingTexts;

	TWeakObjectPtr<ARestaurantGameMode> BoundGameMode;
	int32 DisplayedRating = 100;
	int32 MaxRating = 100;
	bool bSyncedAfterBeginPlay = false;
	bool bNeedsRedraw = true;
};
