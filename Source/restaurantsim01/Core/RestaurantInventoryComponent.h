// 玩家物品欄（組長維護）。掛在 VR Pawn 上，UI 讀它來畫物品欄。
// 規則（docs/PLAN.md）：每個物品占一格，不可疊加。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantInventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRestaurantInventoryChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRestaurantSelectedSlotChanged, int32, SelectedSlot);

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

	/** 直接設定某一格（Item 可以是 None 代表清空） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Inventory")
	bool SetItemAt(int32 SlotIndex, ERestaurantItem Item);

	// ---- 目前選取的格子：互動時「手上拿的東西」就是這一格 ----

	/** 選取的格子變動時觸發（UI 用來畫選取框） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Inventory")
	FOnRestaurantSelectedSlotChanged OnSelectedSlotChanged;

	UFUNCTION(BlueprintPure, Category = "Restaurant|Inventory")
	int32 GetSelectedSlot() const { return SelectedSlot; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Inventory")
	ERestaurantItem GetSelectedItem() const { return GetItemAt(SelectedSlot); }

	UFUNCTION(BlueprintCallable, Category = "Restaurant|Inventory")
	void SetSelectedSlot(int32 SlotIndex);

	/** 選下一格 / 上一格（循環） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Inventory")
	void SelectNextSlot();

	UFUNCTION(BlueprintCallable, Category = "Restaurant|Inventory")
	void SelectPreviousSlot();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Inventory")
	TArray<ERestaurantItem> Slots;

	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Inventory")
	int32 SelectedSlot = 0;

	void EnsureSlots();
};
