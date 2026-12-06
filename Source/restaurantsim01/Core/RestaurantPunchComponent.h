// 出拳判定（組長維護）。左右手各掛一個在 MotionControllerLeftGrip / MotionControllerRightGrip 底下。
// 手的移動速度夠快時碰到對象，就用 UE 標準的 ApplyDamage 造成傷害（docs/PLAN.md：一拳 25）。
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

	/** 手速至少多快才算出拳（公分/秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Punch", meta = (ClampMin = "0"))
	float MinPunchSpeed = 200.f;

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

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	FVector LastLocation = FVector::ZeroVector;
	bool bHasLastLocation = false;
	float HandSpeed = 0.f;

	TMap<TWeakObjectPtr<AActor>, double> LastHitTime;
};
