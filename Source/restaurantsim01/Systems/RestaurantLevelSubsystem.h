// 關卡進程（ian）：一關 5 分鐘的倒數、過關／失敗。WorldSubsystem，每次開始遊戲自動建立，不用放到場景裡。
// 取得方式：C++ GetWorld()->GetSubsystem<URestaurantLevelSubsystem>()；藍圖搜尋「Get RestaurantLevelSubsystem」。
//
// 分工：
//   - 評分（+5／-25、扣到 0）由 alex 的 ARestaurantGameMode 管，這裡不重複做。
//   - 這裡管「時間」（ian 2026-12-07 決定的規則）：
//       時間到 → 打烊（Closing）：排隊的客人離開（不扣分），座位上的客人照常服務完（評分、統計照算）
//              → 座位上最後一位客人離開 → 過關（Cleared）
//       GameMode 評分扣到 0（OnGameOver）→ 失敗（Failed）：所有客人生氣離開，馬上結束。打烊中扣到 0 也一樣。
//       服務完成第 ClearServedCount 位（9 位）客人 → 馬上過關（Cleared，三星），不用等時間到（achen 12/9，#36）
//   - 血漬放著沒清（BloodStainPenaltyComponent 計時）→ ReportBloodStainNotCleaned 扣分（achen 12/9，#4）
//   - 客人系統透過 ReportCustomerServed / ReportCustomerFailed / ReportCustomerKilled 加減分和計數：
//     關卡結束後就不再加減分，統計數字也停住。
//
// kuoyc：倒數計時用 GetRemainingTime，結算畫面綁 OnLevelEnded；評分條綁 GameMode 的 OnRatingChanged。
//        想顯示「打烊了」之類的提示：綁 OnClosingStarted。
//        結算畫面的統計（#13）：在 OnLevelEnded 時讀 GetServedCount / GetRanOutCount / GetWrongItemCount /
//        GetKilledCount / GetElapsedTime。開始新的一關（StartLevel）時歸零。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Systems/Customer.h"
#include "RestaurantLevelSubsystem.generated.h"

class ARestaurantGameMode;

UENUM(BlueprintType)
enum class ERestaurantLevelState : uint8
{
	NotStarted UMETA(DisplayName = "NotStarted"), // 還沒開始（場景裡有 CustomerSpawner 才會開始）
	Playing    UMETA(DisplayName = "Playing"),    // 進行中
	Closing    UMETA(DisplayName = "Closing"),    // 時間到，打烊收尾：不再來客人，座位上的客人服務完（評分照算）
	Cleared    UMETA(DisplayName = "Cleared"),    // 過關：打烊後座位上最後一位客人離開，或服務滿 ClearServedCount 位
	Failed     UMETA(DisplayName = "Failed"),     // 評分扣到 0，失敗（所有客人生氣離開）
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRestaurantClosingStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRestaurantLevelEnded, ERestaurantLevelState, Result);

UCLASS()
class RESTAURANTSIM01_API URestaurantLevelSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	// 開始一關，倒數 LevelDuration 秒。CustomerSpawner 的 BeginPlay 會自動呼叫，一般不用自己叫。
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void StartLevel();

	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	ERestaurantLevelState GetLevelState() const { return LevelState; }

	// 營業中（還沒時間到）：會來新客人、排隊的會入座
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	bool IsPlaying() const { return LevelState == ERestaurantLevelState::Playing; }

	// 營業中或打烊收尾中：評分和統計照算
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	bool IsInProgress() const { return LevelState == ERestaurantLevelState::Playing || LevelState == ERestaurantLevelState::Closing; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	bool IsClosing() const { return LevelState == ERestaurantLevelState::Closing; }

	// 由 CustomerSpawner 呼叫：打烊中座位上的客人都離開了 → 過關
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void FinishClosing();

	// 剩下幾秒（UI 倒數用）。沒在營業中（含打烊）回傳 0。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	float GetRemainingTime() const;

	// 把剩下的時間改成 Seconds 秒（測試指令 restaurant.LevelTime 用）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void SetRemainingTime(float Seconds);

	// 服務完一位客人（餐點送齊）→ GameMode +5、服務完成 +1（營業中或打烊中才有效）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void ReportCustomerServed();

	// 紅燈離開（RanOutOfPatience）／給錯食物（WrongItem）→ GameMode -25、對應的次數 +1（營業中或打烊中才有效）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void ReportCustomerFailed(ECustomerLeaveReason Reason);

	// 客人被打倒 → 打倒 +1，不扣分（企劃）（營業中或打烊中才有效）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void ReportCustomerKilled();

	// 血漬放著沒清（BloodStainPenaltyComponent 呼叫）→ GameMode 扣 Penalty 分、沒清的血漬 +1（營業中或打烊中才有效）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void ReportBloodStainNotCleaned(int32 Penalty);

	// ---- 結算統計（kuoyc 的結算畫面用）----

	// 服務完成的客人數（餐點送齊就算，不用等吃完）
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level|Stats")
	int32 GetServedCount() const { return ServedCount; }

	// 等到紅燈離開的客人數（排隊中或坐著都算）
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level|Stats")
	int32 GetRanOutCount() const { return RanOutCount; }

	// 給錯食物的次數
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level|Stats")
	int32 GetWrongItemCount() const { return WrongItemCount; }

	// 打倒的客人數
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level|Stats")
	int32 GetKilledCount() const { return KilledCount; }

	// 放太久沒清、被扣分的血漬數
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level|Stats")
	int32 GetUncleanedStainCount() const { return UncleanedStainCount; }

	// 是不是「服務滿 ClearServedCount 位」提早過關（false：打烊後過關、失敗、還在進行中）
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level|Stats")
	bool WasClearedByServedCount() const { return bClearedByServedCount; }

	// 這一關撐了幾秒（存活時間）。進行中一直增加，關卡結束後停住；暫停的時間不算。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level|Stats")
	float GetElapsedTime() const;

	// 目前評分（從 GameMode 讀）。場景的 GameMode 不是 BP_RestaurantGameMode 的話回傳 -1。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	int32 GetRating() const;

	// 時間到，開始打烊：Spawner 停止生客人、請排隊的客人離開
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Level")
	FOnRestaurantClosingStarted OnClosingStarted;

	// 關卡結束：Result 是 Cleared（打烊後客人都走了，過關）或 Failed（失敗）。UI 顯示結算畫面。
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Level")
	FOnRestaurantLevelEnded OnLevelEnded;

	// 一關幾秒（企劃 achen 12/11，#31：10 分鐘改成 5 分鐘）
	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Level")
	float LevelDuration = 300.f;

	// 企劃（achen 12/9，#36）：服務完成幾位客人就馬上過關（三星），不用等時間到。0 = 不提早過關
	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Level")
	int32 ClearServedCount = 9;

protected:
	// 只在遊戲中（含 PIE）建立，編輯器預覽視窗不需要。
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	ARestaurantGameMode* GetRestaurantGameMode() const;
	void OnLevelTimerElapsed();
	void EndLevel(ERestaurantLevelState Result);

	UFUNCTION()
	void HandleGameOver();

	ERestaurantLevelState LevelState = ERestaurantLevelState::NotStarted;
	FTimerHandle LevelTimer;

	// 結算統計
	int32 ServedCount = 0;
	int32 RanOutCount = 0;
	int32 WrongItemCount = 0;
	int32 KilledCount = 0;
	int32 UncleanedStainCount = 0;
	bool bClearedByServedCount = false;
	double LevelStartTime = 0.0; // 開始的遊戲時間（GetTimeSeconds，暫停時不會走）
	double LevelEndTime = 0.0;   // 結束的遊戲時間
};
