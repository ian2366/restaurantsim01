// 關卡進程（ian）：一關 10 分鐘的倒數、過關／失敗。WorldSubsystem，每次開始遊戲自動建立，不用放到場景裡。
// 取得方式：C++ GetWorld()->GetSubsystem<URestaurantLevelSubsystem>()；藍圖搜尋「Get RestaurantLevelSubsystem」。
//
// 分工：
//   - 評分（+5／-25、扣到 0）由 alex 的 ARestaurantGameMode 管，這裡不重複做。
//   - 這裡管「時間」：時間到 → 過關（Cleared）；GameMode 評分扣到 0（OnGameOver）→ 失敗（Failed）。
//   - 客人系統透過 ReportCustomerServed / ReportCustomerFailed 加減分：關卡結束後就不再加減分。
//
// kuoyc：倒數計時用 GetRemainingTime，結算畫面綁 OnLevelEnded；評分條綁 GameMode 的 OnRatingChanged。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RestaurantLevelSubsystem.generated.h"

class ARestaurantGameMode;

UENUM(BlueprintType)
enum class ERestaurantLevelState : uint8
{
	NotStarted UMETA(DisplayName = "NotStarted"), // 還沒開始（場景裡有 CustomerSpawner 才會開始）
	Playing    UMETA(DisplayName = "Playing"),    // 進行中
	Cleared    UMETA(DisplayName = "Cleared"),    // 時間到，過關
	Failed     UMETA(DisplayName = "Failed"),     // 評分扣到 0，失敗
};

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

	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	bool IsPlaying() const { return LevelState == ERestaurantLevelState::Playing; }

	// 剩下幾秒（UI 倒數用）。沒在進行中回傳 0。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	float GetRemainingTime() const;

	// 把剩下的時間改成 Seconds 秒（測試指令 restaurant.LevelTime 用）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void SetRemainingTime(float Seconds);

	// 服務完一位客人 → GameMode +5（關卡進行中才有效）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void ReportCustomerServed();

	// 紅燈離開／給錯食物 → GameMode -25（關卡進行中才有效）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Level")
	void ReportCustomerFailed();

	// 目前評分（從 GameMode 讀）。場景的 GameMode 不是 BP_RestaurantGameMode 的話回傳 -1。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Level")
	int32 GetRating() const;

	// 關卡結束：Result 是 Cleared（過關）或 Failed（失敗）。Spawner 停止生客人、UI 顯示結算畫面。
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Level")
	FOnRestaurantLevelEnded OnLevelEnded;

	// 一關幾秒（企劃：10 分鐘）
	UPROPERTY(BlueprintReadWrite, Category = "Restaurant|Level")
	float LevelDuration = 600.f;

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
};
