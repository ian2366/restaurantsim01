// 客人臉上的食材痕跡（neil）：砸中時才加到客人身上（不改 ian 的客人類別）。
// 每個痕跡是幾個壓扁的小球，跟著客人的頭移動；SplatLife 秒後淡出消失，最多疊 MaxSplats 個。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interaction/FoodThrowConfig.h"
#include "FoodSplatComponent.generated.h"

class ACustomer;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS(ClassGroup = (Restaurant))
class RESTAURANTSIM01_API UFoodSplatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFoodSplatComponent();

	static UFoodSplatComponent* FindOrAdd(ACustomer* Customer);

	void AddSplat(EFoodSplatKind Kind);

	int32 GetSplatCount() const { return Splats.Num(); }
	EFoodSplatKind GetSplatKind(int32 Index) const;
	float GetSplatOpacity(int32 Index) const;
	int32 GetSplatPartCount(int32 Index) const;
	UStaticMeshComponent* GetSplatPart(int32 Index, int32 Part) const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
	struct FPart
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FVector Offset = FVector::ZeroVector;   // 頭的座標系：X 往臉前、Y 往客人右邊、Z 往上（公分）
		FVector Size = FVector::OneVector;      // 公分
		FRotator Rotation = FRotator::ZeroRotator;
	};

	struct FSplat
	{
		EFoodSplatKind Kind = EFoodSplatKind::EggFace;
		float Age = 0.f;
		TArray<FPart> Parts;
		TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> MIDs;
	};

	void AddPart(FSplat& Splat, UMaterialInstanceDynamic* MID, const FVector& Offset, const FVector& Size, const FRotator& Rotation = FRotator::ZeroRotator);
	UMaterialInstanceDynamic* MakeMID(const FLinearColor& Color);
	void PlaceParts(const FSplat& Splat) const;
	void RemoveSplat(int32 Index);

	TArray<FSplat> Splats;
};
