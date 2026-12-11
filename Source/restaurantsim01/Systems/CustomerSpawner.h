// 客人生成器（ian）：客人一位一位上門（越來越快，見 SpawnIntervalStart），有空位就入座，沒空位就排隊。
// 使用方式：拖一個到場景「門口」的位置（客人從這裡走進來、吃完走回這裡離開），在 Details 設定 CustomerClass（BP_Customer），
// 並用 Target Point 標出 Seats（座位＋桌面）和 QueuePoints（排隊位置）。
// 高度：Spawner、排隊點、座位點的位置都是「客人身體中心」（站著約離地 90 cm，坐著看椅子高度），
//       桌面點放在桌面上（上菜點放這裡）。
// 場景裡放了 Spawner，開始遊戲時就會自動開始一關（5 分鐘，見 URestaurantLevelSubsystem）。
// 時間到（打烊）：不再生客人、排隊的客人離開（不扣分），座位上的客人照常服務完；座位都空了 → 過關。
// 評分扣到 0（失敗）：所有客人生氣離開。
//
// 企劃規則（2026-12-06 確認）：
//   - 排隊最多 MaxQueueLength 人（12）；排隊時計時照跑，到紅燈就離開（扣分）
//   - 排隊滿了：新客人直接不來，不扣分
//   - 有好幾個空位時隨機選一個（不會永遠先坐 1 號桌）
//   - 客人吃完就離開，座位馬上空出來（achen 12/9：刪掉碗的系統，#31）
//   - 客人坐著被打倒、凳子上有番茄醬：清乾淨之前這個座位不安排客人，清完排隊的人馬上入座（neil #44）
//   - 每個座位的桌面自動放一個上菜點（AServingSpot）：把菜放到桌上 = 給客人
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Systems/Customer.h"
#include "Systems/RestaurantLevelSubsystem.h"
#include "Systems/ServingSpot.h"
#include "CustomerSpawner.generated.h"

class ABloodStain;

USTRUCT(BlueprintType)
struct RESTAURANTSIM01_API FCustomerSeat
{
	GENERATED_BODY()

	// 客人坐下的位置
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<AActor> SeatPoint = nullptr;

	// 桌面位置：上菜點放這裡
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<AActor> TablePoint = nullptr;

	// 目前坐在這裡的客人（空的代表沒人坐）
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<ACustomer> Occupant = nullptr;

	// 桌上的上菜點（開始遊戲時自動在 TablePoint 生成）
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<AServingSpot> ServingSpot = nullptr;
};

UCLASS()
class RESTAURANTSIM01_API ACustomerSpawner : public AActor
{
	GENERATED_BODY()

public:
	ACustomerSpawner();

	UFUNCTION(BlueprintPure, Category = "Restaurant|Spawner")
	int32 GetQueueLength() const { return Queue.Num(); }

	UFUNCTION(BlueprintCallable, Category = "Restaurant|Spawner")
	void StopSpawning();

	// 要生成的客人（選 BP_Customer）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner")
	TSubclassOf<ACustomer> CustomerClass;

	// 企劃（achen 12/11，#31，PLAN 5.1）：來客越來越快。
	// 開場每 SpawnIntervalStart 秒來一位，營業 SpawnRampTime 秒內平均縮短到 SpawnIntervalEnd，之後一直維持。
	// 預設：前 4 分鐘 20 → 8 秒，最後 1 分鐘每 8 秒一位，5 分鐘一局約 26 位。
	// 下一位什麼時候來，是在上一位來的時候決定的（用當下的間隔）。遊戲暫停時不計時。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner", meta = (ClampMin = "0.1", Units = "s"))
	float SpawnIntervalStart = 20.f;

	// 最快的來客間隔（秒）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner", meta = (ClampMin = "0.1", Units = "s"))
	float SpawnIntervalEnd = 8.f;

	// 營業幾秒後到達最快的間隔。0 = 一開始就用 SpawnIntervalEnd
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner", meta = (ClampMin = "0", Units = "s"))
	float SpawnRampTime = 240.f;

	// 營業了 ElapsedSeconds 秒時，下一位客人隔幾秒來
	UFUNCTION(BlueprintPure, Category = "Restaurant|Spawner")
	float GetSpawnIntervalAt(float ElapsedSeconds) const;

	// 開始遊戲時是否馬上來第一位
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner")
	bool bSpawnFirstImmediately = true;

	// 第一位客人在開始後幾秒才來（遊戲時間，暫停時不會走）。
	// kuoyc 的開始選單會在第一幀把遊戲暫停；不延遲的話，第一位客人會在選單出現前就生成、被凍在門口。
	// 0 = BeginPlay 當下就來（自動測試用）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner", meta = (ClampMin = "0", EditCondition = "bSpawnFirstImmediately"))
	float FirstSpawnDelay = 1.f;

	// 企劃（PLAN 5.1）：排隊區 12 個位置（2 排 × 6）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner")
	int32 MaxQueueLength = 12;

	// 每個座位桌面上的上菜點（把菜放到桌上 = 給客人）。預設 AServingSpot；清空就不生成。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner")
	TSubclassOf<AServingSpot> ServingSpotClass;

	// 企劃：3 個座位。只能在場景裡的這個 Spawner 上設定。
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Restaurant|Spawner")
	TArray<FCustomerSeat> Seats;

	// 排隊位置，第 0 個是最前面。人比位置多的話，多出來的都站在最後一個位置。
	// 沒設定的話，排隊的客人站在 Spawner 的位置。
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Restaurant|Spawner")
	TArray<TObjectPtr<AActor>> QueuePoints;

protected:
	virtual void BeginPlay() override;

private:
	void OnSpawnTimer();
	void OnRegularSpawnTimer();
	void ScheduleNextSpawn();
	int32 FindFreeSeat() const;
	ACustomer* SpawnCustomer();
	void SeatCustomer(ACustomer* Customer, int32 SeatIndex);
	void TrySeatFromQueue();
	void UpdateQueuePositions();
	AActor* GetQueueSpot(int32 QueueIndex) const;
	bool IsLevelPlaying() const;

	UFUNCTION()
	void HandleCustomerLeft(ACustomer* Customer, ECustomerLeaveReason Reason);

	UFUNCTION()
	void HandleClosingStarted();

	// 凳子上的番茄醬清乾淨了：排隊的人可以入座（#44）
	UFUNCTION()
	void HandleSeatStainCleaned(ABloodStain* Stain);

	UFUNCTION()
	void HandleLevelEnded(ERestaurantLevelState Result);

	bool HasSeatedCustomer() const;
	void CheckClosingFinished();

	FTimerHandle SpawnTimer;
	FTimerHandle FirstSpawnTimer;

	// 排隊中的客人，第 0 個是最前面
	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Spawner")
	TArray<TObjectPtr<ACustomer>> Queue;
};
