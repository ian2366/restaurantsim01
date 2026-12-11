// 「拿到東西」的飛入動畫（neil 維護）：純視覺，物品欄早就已經更新了。
//
// 流程：從起點彈出來（放大、往上跳、轉一圈）→ 停一下 → 呈弧線飛進物品欄那一格並縮小 → 消失。
// 飛去哪：kuoyc 的 HUD（ARestaurantHUDActor::GetInventorySlotWorldLocation）上、物品放進去的那一格；
//         沒有 HUD（測試、別的 GameMode）就飛到玩家視線下方。
// 用法：AItemFlyout::Spawn(this, 物品, 起點, 玩家 Pawn)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantTypes.h"
#include "ItemFlyout.generated.h"

class UStaticMeshComponent;

UCLASS(NotBlueprintable)
class RESTAURANTSIM01_API AItemFlyout : public AActor
{
	GENERATED_BODY()

public:
	AItemFlyout();

	/** 在 From 彈出 Item 的模型並飛向 Pawn；沒有模型就不生成，回傳 nullptr */
	static AItemFlyout* Spawn(UObject* WorldContext, ERestaurantItem Item, const FVector& From, APawn* Pawn, float Size = 14.f);

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** 彈出（秒） */
	float PopDuration = 0.22f;
	/** 彈出後停住（秒） */
	float HoldDuration = 0.18f;
	/** 飛向玩家（秒） */
	float FlyDuration = 0.38f;
	/** 飛到幾成才開始縮小（0~1） */
	float ShrinkStart = 0.65f;

	/**
	 * 物品放進了物品欄的哪一格（找不到回傳 INDEX_NONE）。
	 * 順序：生成後才變成這個物品的格子（冰箱 AddItem 放進空格）→ 選取的格子（檯面把結果放進手上那格）→ 第一個有這個物品的格子
	 */
	static int32 PickTargetSlot(const TArray<ERestaurantItem>& Before, const TArray<ERestaurantItem>& Now, int32 SelectedSlot, ERestaurantItem Item);

private:
	FVector GetTarget() const;
	/** 開始飛的那一刻決定要飛進哪一格（這時候物品欄已經更新了） */
	void PickSlot();

	TWeakObjectPtr<APawn> TargetPawn;
	ERestaurantItem Item = ERestaurantItem::None;
	TArray<ERestaurantItem> InventoryBefore;
	int32 TargetSlot = INDEX_NONE;
	bool bSlotPicked = false;
	FVector StartLocation = FVector::ZeroVector;
	FVector FlyStart = FVector::ZeroVector;
	float BaseScale = 1.f;
	float Age = 0.f;
};
