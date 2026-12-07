// kuoyc：凝視進度圈（#10、PLAN 5.4、6.2）。
//
// - 資料來自 alex 的 URestaurantGazeComponent：GetGazeTarget()、GetGazeProgress()（0～1）、GetGazeText()。
//   由 ARestaurantHUDActor 每幀把這些傳進 TickHUD()，這個 Widget 不自己去找元件。
// - 中央小圓點：取代 alex 的暫用準心（VR 才顯示；電腦測試模式已經有 alex 畫的準心）。
// - 看著可以凝視的東西時：外圍一圈 36 小段，從正上方順時針亮起；下方深色圓角底顯示提示文字（例如「拿取 蛋」）。
// - 看滿（觸發）時：整圈變綠並閃一下。視線移開就恢復。
// - 版面全部用 C++ 在 WidgetTree 裡產生，不需要材質或圖片。
// - 效能：只有凝視中（圈在動）或狀態改變時，TickHUD() 才回傳 true（要求重繪）。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GazeRingWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UTextBlock;

UCLASS()
class RESTAURANTSIM01_API UGazeRingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * 由 ARestaurantHUDActor 每幀呼叫（暫停中也會呼叫）。
	 * bHasTarget = 正在看可以凝視的東西；Progress = 0～1；Text = 提示文字。
	 * 回傳 true = 畫面有變，需要重繪 WidgetComponent。
	 */
	bool TickHUD(float DeltaSeconds, bool bHasTarget, float Progress, const FText& Text);

	/** 要不要顯示中央小圓點（VR 顯示；電腦測試模式已經有準心，不顯示） */
	void SetShowCenterDot(bool bShow);

	/** 看滿時閃一下的時間（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0.05"))
	float CompletePulseDuration = 0.3f;

	/** Widget 的設計尺寸（像素）。圈的圓心就在正中央 */
	static const FVector2D DesignSize;

	/** 進度圈的直徑（像素，量到小段的外緣）。ARestaurantHUDActor 用它算世界中的大小 */
	static const float RingDiameter;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();
	void ApplyState();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RingCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RingBacking;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CenterDot;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Segments;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TextPill;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	bool bHasTarget = false;
	float Progress = 0.f;
	FText Text;
	bool bShowCenterDot = true;
	bool bCompleted = false;
	float PulseRemaining = 0.f;
	bool bNeedsRedraw = true;
};
