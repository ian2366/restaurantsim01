// kuoyc：開始選單（PLAN 第 8 節、6.2）。
//
// - 由 URestaurantHUDSubsystem 在遊戲開始時自動生成，不用放進地圖。
// - 怎麼讓「按下開始才營業」，不用改 ian 的 CustomerSpawner：
//     關卡一開始（ian 的 Spawner 在 BeginPlay 就 StartLevel）→ 這裡馬上用 alex 的 SetRestaurantPaused(true) 暫停，
//     倒數和客人都停住 → 玩家凝視「開始營業」→ 取消暫停，開始營業。暫停的時間不算進營業時間（GetElapsedTime 不算暫停）。
//   之後 ian 如果加了「不要自動開始」的選項（#22），關卡還沒開始時這裡會改成按下開始才呼叫 StartLevel()，不用再改。
// - 按選單鍵也可以開始（選單鍵本來就是切換暫停）。開始選單開著時，暫停選單不會打開。
// - 「重新開始」（暫停選單）和「再玩一次」（結算畫面）用 RestartLevel() 重新載入，會跳過開始選單，直接開始。
// - 測試時不想每次都看到：主控台 restaurant.ui.StartMenu 0（1 = 顯示，預設）。
// - 擺放方式跟暫停選單一樣（眼睛高度、正前方、固定在世界中、靠牆放近）。VR 剛進地圖時頭盔位置可能還沒更新，
//   所以暫停後等 ShowDelay 秒才擺放、顯示；轉頭超過 RecenterDelay 秒看不到時會重新擺到面前。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StartMenuActor.generated.h"

class APawn;
class ARestaurantGameMode;
class UStartMenuWidget;
class URestaurantGazeButtonComponent;
class UWidgetComponent;

UCLASS(NotPlaceable, Transient)
class RESTAURANTSIM01_API ARestaurantStartMenuActor : public AActor
{
	GENERATED_BODY()

public:
	ARestaurantStartMenuActor();

	virtual void Tick(float DeltaSeconds) override;

	/** 重新載入目前的地圖，跳過開始選單（暫停選單的「重新開始」、結算畫面的「再玩一次」用） */
	static void RestartLevel(const UObject* WorldContext);

	/** OpenLevel 的選項：有這個就跳過開始選單 */
	static const TCHAR* SkipStartMenuOption;

	/** 開始選單開著（或正要打開）。暫停選單看這個決定要不要打開 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|StartMenu")
	bool IsMenuOpen() const { return State == EState::Pending || State == EState::Open; }

	/** 選單離眼睛多遠（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|StartMenu", meta = (ClampMin = "30"))
	float MenuDistance = 160.f;

	/** 在 MenuDistance 時選單的寬度（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|StartMenu", meta = (ClampMin = "1"))
	float MenuWorldWidth = 86.f;

	/** 前方有牆時最近放多近（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|StartMenu", meta = (ClampMin = "20"))
	float MinMenuDistance = 60.f;

	/** 「開始營業」要看幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|StartMenu", meta = (ClampMin = "0.2"))
	float StartDwellTime = 1.5f;

	/** 「離開遊戲」要看幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|StartMenu", meta = (ClampMin = "0.2"))
	float QuitDwellTime = 2.f;

	/** 暫停後等幾秒才擺放、顯示（等頭盔位置更新） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|StartMenu", meta = (ClampMin = "0"))
	float ShowDelay = 0.4f;

	/** 選單離開視線多久後重新擺到面前（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|StartMenu", meta = (ClampMin = "0.2"))
	float RecenterDelay = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|StartMenu", meta = (ClampMin = "20", ClampMax = "180"))
	float RecenterAngle = 65.f;

	// ---- 測試用（只在編輯器 / Development 版作用）：PIE 時在 Outliner 選 RestaurantStartMenuActor_0 ----

	/** 勾一下：等於凝視「開始營業」看滿 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Press Start"))
	bool bDebugPressStart = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class EState : uint8
	{
		WaitingForLevel, // 等 GameMode、關卡開始
		Pending,         // 已經暫停，等 ShowDelay 秒再顯示
		Open,            // 顯示中
		Done,            // 已經開始（或這次不用開始選單）
	};

	void UpdateWaitingForLevel(float DeltaSeconds);
	bool PlaceInFrontOfPlayer();
	void ShowMenu();
	void FinishStart(const TCHAR* Reason);
	void SetButtonsEnabled(bool bEnabled);
	void LayoutButtons(float Scale);
	void UpdateGazeHighlight();
	void UpdateRecenter(float DeltaSeconds);
	void ApplyDebugActions();
	UStartMenuWidget* GetMenuWidget() const;
	bool TryBindGameMode();

	UFUNCTION()
	void HandlePauseChanged(bool bPaused);

	UFUNCTION()
	void HandleStart(APawn* Viewer);

	UFUNCTION()
	void HandleQuit(APawn* Viewer);

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|StartMenu")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|StartMenu")
	TObjectPtr<UWidgetComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|StartMenu")
	TArray<TObjectPtr<URestaurantGazeButtonComponent>> Buttons;

	TWeakObjectPtr<ARestaurantGameMode> BoundGameMode;
	EState State = EState::WaitingForLevel;
	bool bPausedForMenu = false;   // 是開始選單暫停的（開始時要取消暫停）
	bool bResumingByMenu = false;  // 開始選單自己取消暫停中，不要當成「按了選單鍵」
	bool bLeaving = false;         // 按了離開遊戲
	float WaitTime = 0.f;
	float ShowTimer = 0.f;
	float OutOfViewTime = 0.f;
};
