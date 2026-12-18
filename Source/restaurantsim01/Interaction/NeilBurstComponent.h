// 簡單的「一團小粒子」特效（neil 維護）：一群面向鏡頭的小圖片（Material Billboard），
// 每顆有位置、速度、大小變化、淡出。冰箱的冷氣白霧、拿食材時的星星和光圈爆開都用這個。
//
// 用法（C++）：
//   UNeilBurstComponent* Fx = UNeilBurstComponent::Create(Owner, Material, 12);
//   Fx->Emit(世界座標, 速度, 起始大小, 結束大小, 存活秒數);
// 材質要有 Glow 參數（0 = 看不見），這個元件會用它淡入淡出。

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "NeilBurstComponent.generated.h"

class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;

UCLASS(ClassGroup = (Restaurant))
class RESTAURANTSIM01_API UNeilBurstComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UNeilBurstComponent();

	/** 在 Owner 身上建一個（PoolSize = 最多同時幾顆） */
	static UNeilBurstComponent* Create(AActor* Owner, UMaterialInterface* Material, int32 PoolSize, FName Name = NAME_None);

	/** 噴一顆。Gravity 往下（公分/秒²，負的 = 往上飄）；Drag 每秒減速比例；Glow = 最亮時的 Glow 參數 */
	void Emit(const FVector& WorldLocation, const FVector& Velocity, float StartSize, float EndSize, float Life,
		float Gravity = 0.f, float Drag = 0.f, float Glow = 1.f);

	/** 材質有 Color 參數時，所有粒子換成這個顏色 */
	void SetColor(const FLinearColor& Color);

	/** 現在還活著的顆數（測試用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Fx")
	int32 GetLiveCount() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FParticle
	{
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		float Age = 0.f;
		float Life = -1.f;
		float StartSize = 1.f;
		float EndSize = 1.f;
		float Gravity = 0.f;
		float Drag = 0.f;
		float Glow = 1.f;
	};

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialBillboardComponent>> Sprites;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SpriteMIDs;

	TArray<FParticle> Particles;
	int32 NextIndex = 0;
};
