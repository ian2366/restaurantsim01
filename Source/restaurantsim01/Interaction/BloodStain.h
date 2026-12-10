// 血漬（neil 維護，外觀由 rayyo 做）：客人被打倒時由 ian 的 ACustomer 生成（BP_Customer 的 BloodStainClass 選 BP_BloodStain）。
//
// 玩家怎麼清：物品欄選中「打掃用具」（從拖把架拿），光線指著血漬按扳機／電腦模式按 E
//   → 在 CleanDuration（0.5 秒）內慢慢消失（材質 Cleanliness 1 → 0、同時縮小）→ Destroy。拖把留在手上。
//
// 規格照 rayyo 在 #5 的說明：
//   - 用貼地的平面模型，不用 Decal（PICO 上 Decal 限制多）
//   - 生成時隨機轉 Z、隨機選一種形狀（StainMaterials 隨機挑一個，套到所有模型上）
//   - 特效（rayyo 的 NS_BloodSplat、NS_Poof、NS_CleanSparkle）：在藍圖裡加 Niagara 元件、Auto Activate 關掉、加 Tag：
//       FX_Spawn（生成時播）、FX_Poof（生成後 PoofDelay 秒播，蓋住客人消失那一刻）、FX_Clean（開始清的時候播）
//     C++ 用一般元件的 Activate 去開，不直接用 Niagara，免得要改共用的 Build.cs。
//     特效不跟著血漬縮放；清完血漬先消失，等 FXTailTime 秒讓特效播完才 Destroy。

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

	/** 生成時往下找地板貼上去（客人坐在凳子上被打倒時，生成點在半空） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	bool bSnapToFloor = true;

	/** 往下找地板最多找幾公分 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "0", EditCondition = "bSnapToFloor"))
	float FloorSearchDistance = 300.f;

	/** 生成時隨機大小（最小、最大） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	FVector2D RandomScaleRange = FVector2D(0.85f, 1.2f);

	/** 材質上的乾淨程度參數：1 = 髒、0 = 乾淨 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	FName CleanlinessParameterName = TEXT("Cleanliness");

	/** 清掉要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "0.01"))
	float CleanDuration = 0.5f;

	/** 清的時候整片一起縮小（rayyo 的材質會自己從邊緣消失，可以關掉） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	bool bShrinkWhileCleaning = true;

	/** 生成後幾秒播 FX_Poof（客人倒地到消失的時間，ian 的 DeathDelay 2 秒，煙要早一點） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|FX", meta = (ClampMin = "0"))
	float PoofDelay = 1.75f;

	/** 清完之後等幾秒才 Destroy，讓 FX_Clean 播完 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|FX", meta = (ClampMin = "0"))
	float FXTailTime = 0.7f;

	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain")
	bool IsBeingCleaned() const { return bCleaning; }

	/** 血漬本身清乾淨了（特效可能還在播） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain")
	bool IsCleaned() const { return bCleaning && CleanTimeLeft <= 0.f; }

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
	float TailLeft = 0.f;
	float PoofTimeLeft = -1.f; // < 0 = 不用播或已經播了
	bool bCleaning = false;

	/** 打開有這個 Tag 的元件（Niagara 等特效） */
	void ActivateTagged(FName Tag);

	/** 貼到正下方最低的靜態物件表面（地板），跳過凳子、桌子 */
	void SnapToFloor();

	/** 血漬只讓射線（Visibility）點得到，不擋玩家和客人 */
	void SetupCollision();
};
