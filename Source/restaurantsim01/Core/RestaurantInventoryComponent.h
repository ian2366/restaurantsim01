// 玩家物品欄（組長維護）。掛在 VR Pawn 上，UI 讀它來畫物品欄。
// 規則（docs/PLAN.md）：每個物品占一格，不可疊加。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantInventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRestaurantInventoryChanged);

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URestaurantInventoryComponent();

	/** 格數（企劃草圖畫了 5 格） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Inventory", meta = (ClampMin = "1"))
	int32 SlotCount = 5;

	/** 物品欄有變動時觸發（UI 綁這個來重畫） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Inventory")
	FOnRestaurantInventoryChanged OnInventoryChanged;

	/** 放進第一個空格；滿了回傳 false */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Inventory")
	bool AddItem(ERestaurantItem Item);

	/** 取出指定格的物品並清空該格；空格或索引錯誤回傳 None */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Inventory")
	ERestaurantItem TakeItemAt(int32 SlotIndex);

	/** 移除第一個符合的物品；找不到回傳 false */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Inventory")
	bool RemoveItem(ERestaurantItem Item);

	UFUNCTION(BlueprintPure, Category = "Restaurant|Inventory")
	ERestaurantItem GetItemAt(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Restaurant|Inventory")
	TArray<ERestaurantItem> GetSlots() const { return Slots; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Inventory")
	bool HasItem(ERestaurantItem Item) const { return Item != ERestaurantItem::None && Slots.Contains(Item); }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Inventory")
	bool IsFull() const { return !Slots.Contains(ERestaurantItem::None); }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Inventory")
	TArray<ERestaurantItem> Slots;

	void EnsureSlots();
};
