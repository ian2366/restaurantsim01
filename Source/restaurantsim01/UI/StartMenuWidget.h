// kuoyc：開始選單（PLAN 第 8 節、6.2「開始選單的按鈕可用凝視選擇」）。由 ARestaurantStartMenuActor 的 WidgetComponent 顯示。
//
// 版面（像素，DesignSize）：
//   瘋狂廚房
//   營業 10 分鐘・評分扣到 0 就倒閉
//   看著客人 1 秒   查看點單和耐心
//   光線＋扳機      拿取、放入、出餐
//   右握把          用手抓放東西、碰按鈕
//   揮動手把        打客人（不扣分）
//   左蘑菇頭        走路（初代 Vive 左觸控板上下）
//   右蘑菇頭左右    換物品欄（初代 Vive 左右握把）
//   右蘑菇頭前推    放開瞬移（初代 Vive 右觸控板）
//   左手 X／Y       轉向（初代 Vive 左觸控板左右）
//   左手選單鍵      暫停遊戲
//   右手 B 鍵       看配方（初代 Vive 右選單鍵）
//   看著按鈕選擇
//   [ 開始營業 ]   [ 離開遊戲 ]
//
// - 操作說明照 alex 12/16 的按鍵表（Release focus3-2026-12-14，#60、#31），Focus 3／Cosmos 為主、括號是初代 Vive。按鍵改了要一起改這裡。
// - 按鈕只是畫面；真正被凝視的是 Actor 上的 URestaurantGazeButtonComponent（放在 GetButtonCenter() 的位置）。
// - 字的大小以 HTC Vive 初代（每度約 10 像素）為準：1.6 公尺外說明文字約 1.25°、按鈕約 1.7°。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "StartMenuWidget.generated.h"

class UBorder;
class UCanvasPanel;
class USizeBox;
class UTextBlock;

UCLASS()
class RESTAURANTSIM01_API UStartMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 ButtonCount = 2; // 0 = 開始營業、1 = 離開遊戲

	/** 一關幾秒（顯示「營業 N 分鐘」） */
	void SetLevelDuration(float Seconds);

	void SetButtonHint(int32 Index, const FText& Hint);

	/** 正在看哪個按鈕（INDEX_NONE = 都沒看）和進度（0～1） */
	void SetGazeState(int32 HoveredIndex, float Progress);

	/** 打開的動畫（淡入 + 放大） */
	void PlayOpen();

	/** 每幀呼叫。回傳 true = 畫面有變，需要重繪 */
	bool TickMenu(float DeltaSeconds);

	static FVector2D GetButtonCenter(int32 Index);
	static const FVector2D ButtonSize;
	static const FVector2D DesignSize;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();
	void ApplyButtonStyles();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SubtitleText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ButtonFrames;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ButtonHints;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USizeBox>> ButtonFills;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> ButtonFillBars;

	float OpenRemaining = 0.f;
	int32 HoveredIndex = INDEX_NONE;
	float HoverProgress = 0.f;
	bool bNeedsRedraw = true;
};
