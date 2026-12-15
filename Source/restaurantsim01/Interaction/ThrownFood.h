// 丟出去的食材（neil）：飛向客人的臉，砸中後噴粒子、跳 666、在臉上留痕跡。客人本身沒有任何反應。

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

UCLASS(NotBlueprintable)
class RESTAURANTSIM01_API AThrownFood : public AActor
{
	GENERATED_BODY()

public:
	AThrownFood();

	static AThrownFood* Launch(UWorld* World, ERestaurantItem Item, const FTransform& Start, ACustomer* Target, APawn* Thrower);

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

private:
	void Hit();
	void UpdatePop(float DeltaSeconds);
	FVector GetViewerLocation() const;

	ERestaurantItem Item = ERestaurantItem::None;
	FFoodThrowStyle Style;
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
	bool bHit = false;
};
