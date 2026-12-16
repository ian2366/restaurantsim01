// 出拳判定（組長維護）。左右手各掛一個在 MotionControllerLeftGrip / MotionControllerRightGrip 底下。
// 手的移動速度夠快時碰到對象（或已經在對象身上再揮，#60），就用 UE 標準的 ApplyDamage 造成傷害（docs/PLAN.md：一拳 25）。
// 被打的一方（例如客人，ian 負責）覆寫 TakeDamage 或綁 OnTakeAnyDamage 就能收到。

#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "RestaurantPunchComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRestaurantPunch, AActor*, HitActor, float, HandSpeed);

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantPunchComponent : public USphereComponent
{
	GENERATED_BODY()

public:
	URestaurantPunchComponent();

	/** 每拳傷害 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Punch")
	float Damage = 25.f;

	/** 手速至少多快才算出拳（公分/秒）。算的是手相對玩家的速度，走路、瞬移、轉向不算 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Punch", meta = (ClampMin = "0"))
	float MinPunchSpeed = 150.f;

	/** 同一個對象兩拳之間至少間隔幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Punch", meta = (ClampMin = "0"))
	float Cooldown = 0.4f;

	/** true：只打 Pawn / Character（客人）；false：任何可受傷的 Actor */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Punch")
	bool bOnlyHitPawns = true;

	/** 打中時觸發（可以接音效、震動） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Punch")
	FOnRestaurantPunch OnPunch;

	UFUNCTION(BlueprintPure, Category = "Restaurant|Punch")
	float GetHandSpeed() const { return HandSpeed; }

	/** 上次打中這個對象的遊戲時間（秒）；沒打過回傳 -1 */
	double GetLastHitTime(AActor* Target) const
	{
		const double* Last = LastHitTime.Find(Target);
		return Last ? *Last : -1.0;
	}

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** 可以打、而且冷卻時間過了就造成傷害 */
	void TryPunch(AActor* OtherActor);

	/** 玩家（Owner）的座標；自己就是 Owner 的根元件時用世界座標 */
	FTransform GetOwnerSpace() const;

	/** 上一幀手的位置（GetOwnerSpace 裡的座標） */
	FVector LastLocation = FVector::ZeroVector;
	bool bHasLastLocation = false;
	float HandSpeed = 0.f;

	TMap<TWeakObjectPtr<AActor>, double> LastHitTime;
};
