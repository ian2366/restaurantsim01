// kuoyc：看配方鍵叫出來的配方卡（PLAN 6.1、第 8 節、#31、#59）。
//
// - 由 URestaurantHUDSubsystem 在遊戲開始時自動生成（藏起來），不用放進地圖。
// - 綁 alex 的 ARestaurantGameMode::OnRecipeVisibilityChanged：true → 打開；false → 收起。
//   看配方鍵由 alex 的 URestaurantPlayerInputComponent 處理（ToggleRecipe），這裡不碰按鍵。
// - 不會暫停遊戲：客人照樣在等，玩家可以一邊看一邊做菜。
// - 內容跟廚房後牆的配方圖一樣（URecipeViewWidget 裡放一個 URecipeBoardWidget）。
// - 位置：
//     VR（有頭盔）→ 在左手「上方」，跟著左手移動、面向眼睛；物品欄在左手「右邊」，兩個不會重疊（#59）。
//       上下左右從玩家的眼睛看，不用手把自己的座標軸（每種手把的 Grip 軸向不一樣）。
//     電腦測試模式 → 縮小放在畫面左下角。
// - 沒有「關閉」按鈕：卡片一直跟著手，按鈕掃過視線會誤觸。沒有碰撞，凝視、右手光線會直接穿過。
// - 什麼時候會關：再按一次看配方鍵、暫停（GameMode 自動關）、評分扣到 0（GameMode 自動關）、
//   關卡結束（時間到打烊完、服務滿 9 位提早過關）：GameMode 不知道 ian 的關卡結束，所以這裡和結算畫面都會呼叫
//   SetRecipeVisible(false)；結束後再按看配方鍵也不會打開。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RecipeViewActor.generated.h"

class ARestaurantGameMode;
class UCameraComponent;
class URecipeViewWidget;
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

	/** VR：卡片中心在左手上方幾 cm（從眼睛看過去的上方） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView")
	float CardHandUp = 18.f;

	/** VR：卡片中心在左手右邊幾 cm（負的 = 左邊） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView")
	float CardHandRight = 0.f;

	/** VR：卡片寬度（cm）。30 cm：舉到 45 cm 外時食材名稱約 0.9° */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "1"))
	float CardHandWorldWidth = 30.f;

	/** 電腦測試模式：卡片相對於相機的位置（cm）：X 前方、Y 右方、Z 上方 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView")
	FVector CardDesktopOffset = FVector(150.f, -90.f, -43.f);

	/** 電腦測試模式：卡片寬度（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeView", meta = (ClampMin = "1"))
	float CardDesktopWorldWidth = 105.f;

	/** 配方卡是否顯示中 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|RecipeView")
	bool IsViewOpen() const { return bOpen; }

	/** 卡片現在是不是跟著左手（false = 電腦測試模式，在畫面左下角） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|RecipeView")
	bool IsCardOnHand() const { return bOnHand; }

	UWidgetComponent* GetPanel() const { return Panel; }

	// ---- 測試用（只在編輯器 / Development 版作用）：PIE 時在 Outliner 選 RestaurantRecipeViewActor_0 ----

	/** 勾一下：等於按看配方鍵（GameMode 的 ToggleRecipe） */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Toggle Recipe"))
	bool bDebugToggle = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool TryBindGameMode();
	bool TryBindLevel();
	bool IsLevelEnded() const;
	void OpenView();
	void CloseView();
	/** 把卡片放到左手上方（VR）或畫面左下角（電腦）。找不到玩家相機回傳 false */
	bool UpdatePlacement();
	void ApplyDebugActions();
	URecipeViewWidget* GetViewWidget() const;

	UFUNCTION()
	void HandleRecipeVisibilityChanged(bool bVisible);

	UFUNCTION()
	void HandleLevelEnded(ERestaurantLevelState Result);

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|RecipeView")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|RecipeView")
	TObjectPtr<UWidgetComponent> Panel;

	TWeakObjectPtr<ARestaurantGameMode> BoundGameMode;
	TWeakObjectPtr<URestaurantLevelSubsystem> BoundLevel;
	TWeakObjectPtr<USceneComponent> CardParent; // 現在掛在哪（左手或相機）
	bool bOpen = false;
	bool bOnHand = false;
	bool bLevelEnded = false;      // 收到 OnLevelEnded 之後：不再打開
	bool bHideNextTick = false;    // 關卡結束後按了看配方鍵：下一個 Tick 再叫 GameMode 關掉（現在還在廣播中）
};
