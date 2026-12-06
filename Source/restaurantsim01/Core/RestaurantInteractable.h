// 可互動介面（組長維護）。
// 冰箱、水槽、砧板、咖啡機、組裝區、食材放置格、客人、血漬……只要玩家能「按按鈕」或「放東西」的都實作這個介面。
// C++ 呼叫時用 IRestaurantInteractable::Execute_Interact(Target, Instigator, HeldItem)。

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantInteractable.generated.h"

class APawn;

UINTERFACE(MinimalAPI, BlueprintType)
class URestaurantInteractable : public UInterface
{
	GENERATED_BODY()
};

class RESTAURANTSIM01_API IRestaurantInteractable
{
	GENERATED_BODY()

public:
	/** 顯示在按鈕上的文字，例如「拿取」「清理血漬」「給予」 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Interact")
	FText GetInteractionText(APawn* Instigator, ERestaurantItem HeldItem) const;

	/** 玩家拿著 HeldItem（空手是 None）時能不能互動 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Interact")
	bool CanInteract(APawn* Instigator, ERestaurantItem HeldItem) const;

	/**
	 * 執行互動。回傳互動後玩家手上應該拿的東西：
	 * - 冰箱「拿取」：HeldItem=None → 回傳 Egg
	 * - 砧板：HeldItem=Scallion → 回傳 ChoppedScallion
	 * - 放東西進去：回傳 None（手上空了）
	 * - 沒有改變：原樣回傳 HeldItem
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Interact")
	ERestaurantItem Interact(APawn* Instigator, ERestaurantItem HeldItem);

	// 預設實作：沒有文字、可以互動、手上的東西不變。C++ 子類別 override 這三個 _Implementation。
	virtual FText GetInteractionText_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const;
	virtual bool CanInteract_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const;
	virtual ERestaurantItem Interact_Implementation(APawn* Instigator, ERestaurantItem HeldItem);
};
