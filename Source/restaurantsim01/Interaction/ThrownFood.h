// 丟出去的食材（neil，#63）：飛向客人的臉，砸中後噴粒子、跳 666（蛋跳 -1）、在臉上留痕跡、扣客人的血和耐心（照 GetHitRule）。
// 咖啡用潑的：飛出去的是一團液體、後面拖著水花。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantTypes.h"
#include "Interaction/FoodThrowConfig.h"
#include "ThrownFood.generated.h"

class ACustomer;
class APawn;
class UNeilBurstComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class USoundBase;

UCLASS(NotBlueprintable)
class RESTAURANTSIM01_API AThrownFood : public AActor
{
	GENERATED_BODY()

public:
	AThrownFood();

	/** bHurts：砸中時扣血、減耐心（示範用的丟法不扣） */
	static AThrownFood* Launch(UWorld* World, ERestaurantItem Item, const FTransform& Start, ACustomer* Target, APawn* Thrower, bool bHurts);

	/** 臉的位置（客人頭的碰撞球往臉的方向 15 cm）；客人消失後停在最後的位置 */
	static FVector GetFacePoint(const ACustomer* Customer);

	ERestaurantItem GetItem() const { return Item; }
	bool HasHit() const { return bHit; }
	float GetFlightAlpha() const;
	FVector GetAimPoint() const { return AimPoint; }
	FVector GetImpactLocation() const { return ImpactLocation; }
	UTextRenderComponent* GetPopText() const { return PopText; }
	UStaticMeshComponent* GetMesh() const { return Mesh; }
	int32 GetBurstLiveCount() const;
	/** 砸中時另外播的迷因音效（沒有就是 nullptr） */
	USoundBase* GetPlayedMemeSound() const { return PlayedMeme; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** 666 */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> PopText;

	UPROPERTY(Transient)
	TObjectPtr<UNeilBurstComponent> Burst;

	/** 咖啡飛行中的水花（自己的粒子池，不會吃掉砸中時的粒子） */
	UPROPERTY(Transient)
	TObjectPtr<UNeilBurstComponent> Trail;

private:
	void Hit();
	void HurtTarget();
	void UpdatePop(float DeltaSeconds);
	FVector GetViewerLocation() const;

	ERestaurantItem Item = ERestaurantItem::None;
	FFoodThrowStyle Style;
	FFoodThrowHitRule Rule;
	TWeakObjectPtr<ACustomer> Target;
	TWeakObjectPtr<APawn> Thrower;

	FVector StartLocation = FVector::ZeroVector;
	FRotator StartRotation = FRotator::ZeroRotator;
	FVector AimPoint = FVector::ZeroVector;
	FVector ImpactLocation = FVector::ZeroVector;
	FVector PopBase = FVector::ZeroVector;
	FVector BounceVelocity = FVector::ZeroVector;
	float Time = 0.f;
	float TimeSinceHit = 0.f;
	float TrailTimer = 0.f;
	bool bHit = false;
	bool bHurts = false;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> PlayedMeme;
};
