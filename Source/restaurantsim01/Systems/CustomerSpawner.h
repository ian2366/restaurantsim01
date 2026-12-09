// 客人生成器（ian）：每 SpawnInterval 秒來一位客人，有空位就入座，沒空位就排隊。
// 使用方式：拖一個到場景「門口」的位置（客人從這裡走進來、吃完走回這裡離開），在 Details 設定 CustomerClass（BP_Customer），
// 並用 Target Point 標出 Seats（座位＋桌面）和 QueuePoints（排隊位置）。
// 高度：Spawner、排隊點、座位點的位置都是「客人身體中心」（站著約離地 90 cm，坐著看椅子高度），
//       桌面點放在桌面上（菜和髒碗放這裡）。
// 場景裡放了 Spawner，開始遊戲時就會自動開始一關（10 分鐘，見 URestaurantLevelSubsystem）。
// 時間到（打烊）：不再生客人、排隊的客人離開（不扣分），座位上的客人照常服務完；座位都空了 → 過關。
// 評分扣到 0（失敗）：所有客人生氣離開。
//
// 企劃規則（2026-12-06 確認）：
//   - 排隊最多 MaxQueueLength 人（12）；排隊時計時照跑，到紅燈就離開（扣分）
//   - 排隊滿了：新客人直接不來，不扣分
//   - 有好幾個空位時隨機選一個（不會永遠先坐 1 號桌）
//   - 吃完的客人會在桌上留髒碗；髒碗沒拿走之前，這個座位不能坐
//   - 每個座位的桌面自動放一個上菜點（AServingSpot）：把菜放到桌上 = 給客人
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Systems/Customer.h"
#include "Systems/RestaurantLevelSubsystem.h"
#include "Systems/ServingSpot.h"
#include "CustomerSpawner.generated.h"

USTRUCT(BlueprintType)
struct RESTAURANTSIM01_API FCustomerSeat
{
	GENERATED_BODY()

	// 客人坐下的位置
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<AActor> SeatPoint = nullptr;

	// 桌面位置：客人吃完後髒碗放這裡
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<AActor> TablePoint = nullptr;

	// 目前坐在這裡的客人（空的代表沒人坐）
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<ACustomer> Occupant = nullptr;

	// 桌上還沒收走的髒碗（有的話這個座位不能坐）
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Seat")
	TObjectPtr<AActor> DirtyBowl = nullptr;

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

	// 髒碗被拿走時呼叫，座位就會空出來讓排隊的人入座。
	// 用預設的 ADirtyBowl 不用叫（碗被拿起時會 Destroy，這裡自動收到）。
	// neil 如果換成自己的碗、拿起時不 Destroy，就要叫這個。
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Spawner")
	void NotifyDirtyBowlRemoved(AActor* Bowl);

	// 要生成的客人（選 BP_Customer）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner")
	TSubclassOf<ACustomer> CustomerClass;

	// 企劃：每 30 秒進一位客人
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner")
	float SpawnInterval = 30.f;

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

	// 客人吃完後留在桌上的髒碗。預設是 ADirtyBowl（扁圓柱替代品，可以用光線拿起來）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Spawner")
	TSubclassOf<AActor> DirtyBowlClass;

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
	void HandleBowlDestroyed(AActor* DestroyedActor);

	UFUNCTION()
	void HandleClosingStarted();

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
