// 拖把架（neil 維護）：打掃用具的放置處，PLAN 7.3「左下角（初始）」。
//
// 玩家怎麼用（光線指著按扳機／電腦模式按 E）：
//   - 物品欄選中的格子是空的 → 拿走拖把，那格變成「打掃用具」
//   - 選中「打掃用具」→ 放回去，那格變空
//
// 藍圖外觀：拖把本身的模型元件加 Tag「Tool」，拖把被拿走時會隱藏。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "CleaningToolStand.generated.h"

UCLASS(Blueprintable)
class RESTAURANTSIM01_API ACleaningToolStand : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	ACleaningToolStand();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|CleaningTool")
	TObjectPtr<USceneComponent> Root;

	/** 一開始架上有沒有拖把 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|CleaningTool")
	bool bStartWithTool = true;

	UFUNCTION(BlueprintPure, Category = "Restaurant|CleaningTool")
	bool HasTool() const { return bHasTool; }

	// ---- IRestaurantInteractable ----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

protected:
	virtual void BeginPlay() override;

private:
	void RefreshToolVisibility();

	bool bHasTool = true;
};
