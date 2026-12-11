// 餐廳 GameMode（組長維護）：餐廳評分與遊戲結束。
// 規則（docs/PLAN.md「餐廳評分」）：初始 100、上限 100；服務完一位客人 +5；紅狀態離開或給錯食物 -25；扣到 0 遊戲結束。
// 客人系統（ian）在對應時機呼叫 ReportCustomerServed / ReportCustomerFailed 即可。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RestaurantGameMode.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRestaurantRatingChanged, int32, NewRating, int32, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRestaurantGameOver);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRestaurantPauseChanged, bool, bPaused);

UCLASS()
class RESTAURANTSIM01_API ARestaurantGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Restaurant|Rating")
	int32 InitialRating = 100;

	/** 評分上限（企劃：100）。0 = 不設上限 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Restaurant|Rating", meta = (ClampMin = "0"))
	int32 MaxRating = 100;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Restaurant|Rating")
	int32 ServedBonus = 5;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Restaurant|Rating")
	int32 FailedPenalty = 25;

	/** 評分變動（UI 的評分條綁這個） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Rating")
	FOnRestaurantRatingChanged OnRatingChanged;

	/** 評分扣到 0 */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Rating")
	FOnRestaurantGameOver OnGameOver;

	/** 服務完一位客人 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Rating")
	void ReportCustomerServed();

	/** 紅狀態客人離開，或給錯食物 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Rating")
	void ReportCustomerFailed();

	/** 直接加減分（正數加分、負數扣分） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Rating")
	void AddRating(int32 Delta);

	UFUNCTION(BlueprintPure, Category = "Restaurant|Rating")
	int32 GetRating() const { return Rating; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Rating")
	bool IsGameOver() const { return bGameOver; }

	// ---- 暫停（PLAN 6.1：選單鍵開啟暫停選單） ----
	// 選單鍵（Vive 左手 Menu、鍵盤 M）會呼叫 TogglePause。暫停時整個世界停住：客人、耐心、關卡倒數都不動。
	// 暫停中凝視還能用，但只對「Tick Even When Paused」打勾的 Actor 有效（暫停選單 Actor 要勾，
	// Class Defaults → Actor Tick → Tick Even When Paused），所以不會凝視到冰箱、咖啡機。

	/** 暫停狀態改變（kuoyc 的暫停選單綁這個：true 顯示、false 收起） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Pause")
	FOnRestaurantPauseChanged OnPauseChanged;

	/** 暫停 / 繼續。遊戲結束後不能暫停。回傳是否成功 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Pause")
	bool SetRestaurantPaused(bool bPaused);

	/** 切換暫停（選單鍵、暫停選單的「繼續」按鈕都可以呼叫） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Pause")
	void TogglePause();

	UFUNCTION(BlueprintPure, Category = "Restaurant|Pause")
	bool IsRestaurantPaused() const;

	/** 從任何地方取得目前的 GameMode（不是這個類別則回傳 nullptr） */
	UFUNCTION(BlueprintPure, Category = "Restaurant", meta = (WorldContext = "WorldContextObject"))
	static ARestaurantGameMode* GetRestaurantGameMode(const UObject* WorldContextObject);

protected:
	virtual void BeginPlay() override;

	/** 遊戲結束時呼叫，藍圖子類別可以覆寫（例如顯示結算畫面） */
	UFUNCTION(BlueprintNativeEvent, Category = "Restaurant|Rating")
	void HandleGameOver();

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Rating")
	int32 Rating = 100;

	bool bGameOver = false;
};
