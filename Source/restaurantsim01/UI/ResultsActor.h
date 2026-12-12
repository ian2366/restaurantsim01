// kuoyc：結算畫面（PLAN 第 8 節、#13）。
//
// - 由 URestaurantHUDSubsystem 在遊戲開始時自動生成（藏起來），不用放進地圖。
// - 綁 ian 的 URestaurantLevelSubsystem::OnLevelEnded：過關（Cleared）或失敗（Failed）時出現在玩家正前方，
//   顯示最終評分和 #13 的統計（服務完成、等太久離開、給錯餐點、打倒客人、營業時間）。
// - 結局（#36）：過關時打死人數到 VillainKills／PoliceKills／LegendKills 會變成打人結局（標題、說明、音效不同）。
// - 按鈕用 alex 的 URestaurantGazeButtonComponent：
//     再玩一次（看 1.5 秒）→ 重新載入目前的地圖（跳過開始選單）
//     離開遊戲（看 2 秒）  → QuitGame（PIE 中是停止 Play）
// - 關卡結束後遊戲不會暫停（客人動畫照跑），所以不需要 Tick Even When Paused，但還是勾著，以防之後改成暫停。
// - 擺放方式跟暫停選單一樣（FRestaurantUIStyle::ComputeFloatingMenuPlacement）：眼睛高度、正前方、固定在世界中。
//   玩家轉頭或走開、超過 RecenterDelay 秒看不到結算畫面時，會重新擺到面前，不會找不到。
// - 結算畫面出現時，暫停選單不會再打開（見 ARestaurantPauseMenuActor::HandlePauseChanged），
//   看配方的畫面也會關掉（SetRecipeVisible(false)，alex 交代的：GameMode 不知道 ian 的關卡結束）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UI/ResultsWidget.h"
#include "ResultsActor.generated.h"

class APawn;
class URestaurantGazeButtonComponent;
class URestaurantLevelSubsystem;
class UWidgetComponent;
enum class ERestaurantLevelState : uint8;

UCLASS(NotPlaceable, Transient)
class RESTAURANTSIM01_API ARestaurantResultsActor : public AActor
{
	GENERATED_BODY()

public:
	ARestaurantResultsActor();

	virtual void Tick(float DeltaSeconds) override;

	/** 結算畫面離眼睛多遠（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "30"))
	float MenuDistance = 160.f;

	/** 在 MenuDistance 時的寬度（cm）。放近時等比例縮小，看起來一樣大 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "1"))
	float MenuWorldWidth = 82.f;

	/** 前方有牆時最近放多近（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "20"))
	float MinMenuDistance = 60.f;

	/** 「再玩一次」要看幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "0.2"))
	float PlayAgainDwellTime = 1.5f;

	/** 「離開遊戲」要看幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "0.2"))
	float QuitDwellTime = 2.f;

	/** 星星門檻（#33 C，achen 決定）：服務完成幾位以上拿 3／2／1 星。倒閉（評分扣到 0）沒有星星 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "0"))
	int32 ThreeStarServed = 9;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "0"))
	int32 TwoStarServed = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "0"))
	int32 OneStarServed = 3;

	/** 打人結局（#36）：打烊時打死幾位以上變成黑心名廚／警察查封／都市傳說（越多越優先）。倒閉不受影響。
	 *  achen 12/11（#31）：一局改成 5 分鐘、約 26 位客人，門檻從 5／15／30 改成 5／12／20 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "1"))
	int32 VillainKills = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "1"))
	int32 PoliceKills = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "1"))
	int32 LegendKills = 20;

	/** 依是否過關和打死人數決定結局 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Results")
	ERestaurantEnding ComputeEnding(bool bCleared, int32 KilledCount) const;

	/** 用目前關卡的打死人數決定結局（音效用） */
	ERestaurantEnding GetCurrentEnding(bool bCleared) const;

	/** 依服務完成人數算星星（0～3），OutServedToNext = 再服務幾位可以多一顆星（已經 3 星是 0） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Results")
	int32 ComputeStars(int32 ServedCount, bool bCleared, int32& OutServedToNext) const;

	/** 結算畫面離開視線（偏離視線中心超過 RecenterAngle 度）多久後重新擺到面前（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "0.2"))
	float RecenterDelay = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Results", meta = (ClampMin = "20", ClampMax = "180"))
	float RecenterAngle = 65.f;

	UFUNCTION(BlueprintPure, Category = "Restaurant|Results")
	bool IsResultsOpen() const { return bOpen; }

	/** 直接顯示結算畫面（一般由 OnLevelEnded 自動呼叫） */
	void ShowResults(const FRestaurantResultsData& Data);

	// ---- 測試用（只在編輯器 / Development 版作用）：PIE 時在 Outliner 選 RestaurantResultsActor_0 ----

	/** 勾一下：用目前的統計預覽「過關」結算畫面（關卡不會真的結束） */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Preview Cleared"))
	bool bDebugPreviewCleared = false;

	/** 勾一下：用目前的統計預覽「失敗」結算畫面（關卡不會真的結束） */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Preview Failed"))
	bool bDebugPreviewFailed = false;

	/** 預覽時把打死人數改成這個數字（-1 = 用目前的統計），測試打人結局用：例如填 15 再勾 Debug Preview Cleared */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Preview Killed Count", ClampMin = "-1"))
	int32 DebugPreviewKilledCount = -1;

	/** 勾一下：收起預覽 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Hide"))
	bool bDebugHide = false;

	/** 勾一下：營業時間剩 3 秒（呼叫 ian 的 SetRemainingTime，等於 restaurant.LevelTime 3）→ 打烊，座位上的客人走完就真的過關 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug End Level Soon"))
	bool bDebugEndLevelSoon = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool TryBindLevel();
	FRestaurantResultsData GatherResults(bool bCleared) const;
	bool PlaceInFrontOfPlayer();
	void HideResults();
	void SetButtonsEnabled(bool bEnabled);
	void LayoutButtons(float Scale);
	void UpdateGazeHighlight();
	void UpdateRecenter(float DeltaSeconds);
	void ApplyDebugActions();
	UResultsWidget* GetResultsWidget() const;

	UFUNCTION()
	void HandleLevelEnded(ERestaurantLevelState Result);

	UFUNCTION()
	void HandlePlayAgain(APawn* Viewer);

	UFUNCTION()
	void HandleQuit(APawn* Viewer);

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|Results")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|Results")
	TObjectPtr<UWidgetComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|Results")
	TArray<TObjectPtr<URestaurantGazeButtonComponent>> Buttons;

	TWeakObjectPtr<URestaurantLevelSubsystem> BoundLevel;
	bool bOpen = false;
	bool bLeaving = false; // 已經按了再玩一次／離開，不要再觸發
	float OutOfViewTime = 0.f;
};
