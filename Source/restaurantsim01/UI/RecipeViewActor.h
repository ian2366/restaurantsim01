// kuoyc：看配方鍵叫出來的配方畫面（PLAN 6.1、#31，achen 12/11 決定）。
//
// - 由 URestaurantHUDSubsystem 在遊戲開始時自動生成（藏起來），不用放進地圖。
// - 綁 alex 的 ARestaurantGameMode::OnRecipeVisibilityChanged：true → 出現在玩家正前方；false → 收起。
//   看配方鍵（Vive 右手 Menu、鍵盤 R）由 alex 的 URestaurantPlayerInputComponent 處理（ToggleRecipe），這裡不碰按鍵。
// - 不會暫停遊戲：客人照樣在等，玩家可以一邊看一邊走去拿食材、做菜。物品欄照常顯示（不像暫停選單會藏起來）。
// - 內容跟廚房後牆的配方圖一樣（URecipeViewWidget 裡放一個 URecipeBoardWidget）。
// - 「關閉」按鈕用 alex 的 URestaurantGazeButtonComponent：看 1 秒或用右手光線按扳機 → SetRecipeVisible(false)。
// - 位置：打開的那一刻放在玩家眼睛高度、正前方 1.6 公尺，之後固定在世界中（VR 比較不暈），擺法跟暫停選單一樣
//   （FRestaurantUIStyle::ComputeFloatingMenuPlacement，前方有牆會放近、等比例縮小）。
//   轉頭或走開、超過 RecenterDelay 秒看不到時，重新擺到面前（跟結算畫面一樣）。
//   打開時視線落在配方的第 2 列附近，下緣在物品欄（電腦模式在畫面下方）上面，不會蓋住。
// - 什麼時候會關：再按一次看配方鍵、看「關閉」、暫停（GameMode 自動關）、評分扣到 0（GameMode 自動關）、
//   關卡結束（時間到打烊完、服務滿 9 位提早過關）：GameMode 不知道 ian 的關卡結束，所以這裡和結算畫面都會呼叫
//   SetRecipeVisible(false)；結束後再按看配方鍵也不會打開。
// - 收起時按鈕的碰撞全部關掉，不會擋到遊戲中的凝視、右手光線。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RecipeViewActor.generated.h"

class APawn;
class ARestaurantGameMode;
class URecipeViewWidget;
class URestaurantGazeButtonComponent;
class URestaurantLevelSubsystem;
class UWidgetComponent;
enum class ERestaurantLevelState : uint8;

UCLASS(NotPlaceable, Transient)
class RESTAURANTSIM01_API ARestaurantRecipeViewActor : public AActor
{
	GENERATED_BODY()

public:
	ARestaurantRecipeViewActor();

	virtual void Tick(float DeltaSeconds) override;

	/** 配方畫面離眼睛多遠（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "30"))
	float MenuDistance = 160.f;

	/** 在 MenuDistance 時的寬度（cm）。放近時等比例縮小，看起來一樣大 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "1"))
	float MenuWorldWidth = 100.f;

	/** 前方有牆時最近放多近（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "20"))
	float MinMenuDistance = 60.f;

	/** 「關閉」要看幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "0.2"))
	float CloseDwellTime = 1.f;

	/** 看不到配方畫面時，要不要重新擺到面前 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView")
	bool bRecenterWhenOutOfView = true;

	/** 配方畫面離開視線（偏離視線中心超過 RecenterAngle 度）多久後重新擺到面前（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "0.2"))
	float RecenterDelay = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "20", ClampMax = "180"))
	float RecenterAngle = 70.f;

	/** 配方畫面離眼睛超過這個距離（cm）也算看不到：開著配方邊走邊做菜，往後退或走到別的工作台時會跟過來 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "100"))
	float RecenterMaxDistance = 280.f;

	/** 配方畫面是否顯示中 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|RecipeView")
	bool IsViewOpen() const { return bOpen; }

	/** 「關閉」按鈕（測試用） */
	URestaurantGazeButtonComponent* GetCloseButton() const { return CloseButton; }

	// ---- 測試用（只在編輯器 / Development 版作用）：PIE 時在 Outliner 選 RestaurantRecipeViewActor_0 ----

	/** 勾一下：等於按看配方鍵（GameMode 的 ToggleRecipe） */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Toggle Recipe"))
	bool bDebugToggle = false;

	/** 勾一下：等於凝視「關閉」看滿 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Press Close"))
	bool bDebugPressClose = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool TryBindGameMode();
	bool TryBindLevel();
	bool IsLevelEnded() const;
	void OpenView();
	void CloseView();
	bool PlaceInFrontOfPlayer();
	void SetButtonEnabled(bool bEnabled);
	void LayoutButton(float Scale);
	void UpdateButtonHighlight();
	void UpdateRecenter(float DeltaSeconds);
	void ApplyDebugActions();
	URecipeViewWidget* GetViewWidget() const;

	UFUNCTION()
	void HandleRecipeVisibilityChanged(bool bVisible);

	UFUNCTION()
	void HandleLevelEnded(ERestaurantLevelState Result);

	UFUNCTION()
	void HandleClose(APawn* Viewer);

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|RecipeView")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|RecipeView")
	TObjectPtr<UWidgetComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|RecipeView")
	TObjectPtr<URestaurantGazeButtonComponent> CloseButton;

	TWeakObjectPtr<ARestaurantGameMode> BoundGameMode;
	TWeakObjectPtr<URestaurantLevelSubsystem> BoundLevel;
	bool bOpen = false;
	bool bLevelEnded = false;      // 收到 OnLevelEnded 之後：不再打開
	bool bHideNextTick = false;    // 關卡結束後按了看配方鍵：下一個 Tick 再叫 GameMode 關掉（現在還在廣播中）
	float OutOfViewTime = 0.f;
};
