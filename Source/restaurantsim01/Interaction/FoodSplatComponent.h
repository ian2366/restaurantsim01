// 客人臉上的食材痕跡（neil）：砸中時才加到客人身上（不改 ian 的客人類別）。
// 每個痕跡是一層剛好包住頭的薄球殼（半透明），把 FFoodSplatTextures 畫的圖從臉正前方投影上去，順著頭的弧度。
// （不用貼花：專案的 Forward Shading + MSAA 下貼花的透明度混不對，深色會變得很淡。）
// 球殼跟著頭移動、轉動（低頭、轉頭也貼在臉上）；SplatLife 秒後淡出消失，最多疊 MaxSplats 個。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interaction/FoodThrowConfig.h"
#include "FoodSplatComponent.generated.h"

class ACustomer;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UCLASS(ClassGroup = (Restaurant))
class RESTAURANTSIM01_API UFoodSplatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFoodSplatComponent();

	static UFoodSplatComponent* FindOrAdd(ACustomer* Customer);

	/** 臉朝的方向：跟著 head 骨頭轉（低頭、轉頭），骨架預設姿勢時就是客人正前方。沒有 head 骨頭就用客人的方向 */
	static FQuat GetFaceRotation(const ACustomer* Customer);

	void AddSplat(EFoodSplatKind Kind);

	int32 GetSplatCount() const { return Splats.Num(); }
	EFoodSplatKind GetSplatKind(int32 Index) const;
	float GetSplatOpacity(int32 Index) const;
	UStaticMeshComponent* GetSplatShell(int32 Index) const;

	/** 球殼半徑（公分）：頭的碰撞球中心到臉表面約 20 cm，稍微大一點才不會被皮膚蓋住 */
	static constexpr float ShellRadius = 20.8f;

	/** 圖在臉上的半寬（公分） */
	static float GetPictureHalfWidth(EFoodSplatKind Kind);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
	struct FSplat
	{
		EFoodSplatKind Kind = EFoodSplatKind::EggFace;
		float Age = 0.f;
		TWeakObjectPtr<UStaticMeshComponent> Shell;
		TWeakObjectPtr<UMaterialInstanceDynamic> MID;
	};

	void PlaceShell(const FSplat& Splat) const;
	void RemoveSplat(int32 Index);

	TArray<FSplat> Splats;
	int32 NextSortOrder = 0;
};
