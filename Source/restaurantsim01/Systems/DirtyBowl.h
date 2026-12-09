// 桌上的髒碗（ian）：客人吃完後由 CustomerSpawner 放到桌上，拿走之前那個座位不能坐。
//
// 玩家怎麼拿（已經接好 alex 的互動系統）：
//   右手光線指著髒碗、按扳機（鍵盤 E）→ 物品欄目前選的那格放進 ERestaurantItem::DirtyBowl，桌上的碗消失，座位空出來。
//   目前選的那格不是空的就拿不起來（物品不能疊加）。之後拿去水槽洗是 neil 的水槽處理。
//
// 預設外觀是 rayyo 的 /Game/Art/Props/SM_DirtyBowl（找不到才用引擎的扁圓柱替代）。
// 客人有點咖啡的話，碗右邊 20 cm 還會有一個髒咖啡杯 SM_DirtyCoffeeCup（CustomerSpawner 生成時呼叫 SetWithCup）。
// 杯子跟碗是一起的：光線指杯子或碗都能拿，拿起來物品欄只放 DirtyBowl，杯子一起消失（物品欄沒有「髒杯子」這一項）。
// 要換別的模型：建一個藍圖子類別（例如 BP_DirtyBowl），換 Mesh，再到場景裡 CustomerSpawner 的 DirtyBowlClass 選它。
// neil 想用自己的碗也可以：DirtyBowlClass 選任何 Actor 都行，拿起時呼叫 Spawner 的 NotifyDirtyBowlRemoved 或直接 Destroy。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "DirtyBowl.generated.h"

class UStaticMeshComponent;

UCLASS()
class RESTAURANTSIM01_API ADirtyBowl : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	ADirtyBowl();

	// 要不要顯示髒咖啡杯（客人有點咖啡 = true）
	UFUNCTION(BlueprintCallable, Category = "Restaurant|DirtyBowl")
	void SetWithCup(bool bInWithCup);

	UFUNCTION(BlueprintPure, Category = "Restaurant|DirtyBowl")
	bool HasCup() const { return bWithCup; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|DirtyBowl")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|DirtyBowl")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// 髒咖啡杯（預設隱藏）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|DirtyBowl")
	TObjectPtr<UStaticMeshComponent> CupMesh;

	// ---- IRestaurantInteractable（alex 的互動介面）----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

private:
	bool bWithCup = false;
};
