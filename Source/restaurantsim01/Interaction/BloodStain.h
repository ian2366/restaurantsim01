// 血漬（neil 維護，外觀由 rayyo 做）：客人被打倒時由 ian 的 ACustomer 生成（BP_Customer 的 BloodStainClass 選 BP_BloodStain）。
//
// 玩家怎麼清：物品欄選中「打掃用具」（從拖把架拿），光線指著血漬按扳機／電腦模式按 E
//   → 在 CleanDuration（0.5 秒）內慢慢消失（材質 Cleanliness 1 → 0、同時縮小）→ Destroy。拖把留在手上。
//
// 規格照 rayyo 在 #5 的說明：
//   - 用貼地的平面模型，不用 Decal（PICO 上 Decal 限制多）
//   - 生成時隨機轉 Z、隨機選一種形狀（StainMaterials 隨機挑一個，套到所有模型上）
//   - 特效（NS_BloodSplat、NS_Poof、NS_CleanSparkle）在藍圖的 OnStainSpawned／OnCleaningStarted 裡播
//     （C++ 不直接用 Niagara，免得要改共用的 Build.cs）

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "BloodStain.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS(Blueprintable)
class RESTAURANTSIM01_API ABloodStain : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	ABloodStain();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	TObjectPtr<USceneComponent> Root;

	/** 血漬形狀（材質）。有填就隨機挑一個套到所有模型上；空的就用模型本身的材質 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	TArray<TObjectPtr<UMaterialInterface>> StainMaterials;

	/** 生成時隨機轉 Z */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	bool bRandomYaw = true;

	/** 生成時隨機大小（最小、最大） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	FVector2D RandomScaleRange = FVector2D(0.85f, 1.2f);

	/** 材質上的乾淨程度參數：1 = 髒、0 = 乾淨 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	FName CleanlinessParameterName = TEXT("Cleanliness");

	/** 清掉要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "0.01"))
	float CleanDuration = 0.5f;

	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain")
	bool IsBeingCleaned() const { return bCleaning; }

	/** 生成時呼叫：藍圖在這裡播 NS_BloodSplat、NS_Poof */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|BloodStain")
	void OnStainSpawned();

	/** 開始清的那一刻呼叫：藍圖在這裡播 NS_CleanSparkle */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|BloodStain")
	void OnCleaningStarted();

	// ---- IRestaurantInteractable ----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> StainMIDs;

	FVector BaseScale = FVector::OneVector;
	float CleanTimeLeft = 0.f;
	bool bCleaning = false;
};
