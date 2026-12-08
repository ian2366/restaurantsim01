// 桌上的髒碗（ian）：客人吃完後由 CustomerSpawner 放到桌上，拿走之前那個座位不能坐。
//
// 玩家怎麼拿（已經接好 alex 的互動系統）：
//   右手光線指著髒碗、按扳機（鍵盤 E）→ 物品欄目前選的那格放進 ERestaurantItem::DirtyBowl，桌上的碗消失，座位空出來。
//   目前選的那格不是空的就拿不起來（物品不能疊加）。之後拿去水槽洗是 neil 的水槽處理。
//
// 預設外觀是 rayyo 的 /Game/Art/Props/SM_DirtyBowl（找不到才用引擎的扁圓柱替代）。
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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|DirtyBowl")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// ---- IRestaurantInteractable（alex 的互動介面）----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;
};
