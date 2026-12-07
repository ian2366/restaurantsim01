// 實體物品標籤（組長維護）。掛在「拿在手上的實體東西」上，標記它是哪一種 ERestaurantItem。
//
// 用途（docs/PLAN.md 6.1：用握把鍵抓取料理，把料理放到客人桌上就算給予）：
//   - neil：可抓取的食材、料理、咖啡、碗、打掃用具的藍圖都加這個元件，Details 設定 Item
//   - ian：AServingSpot 在實體物件放到桌上時，用 GetItemOfActor 讀出是哪道菜，再呼叫 PlaceItem
//   - 想知道任意 Actor 是什麼物品：GetItemOfActor（沒有這個元件就是 None）
//
// 這個元件只記錄「是什麼」，不處理抓取、吸附；抓取用 VR 範本的 GrabComponent。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantItemComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRestaurantItemTypeChanged, ERestaurantItem, NewItem, ERestaurantItem, OldItem);

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantItemComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URestaurantItemComponent();

	/** 這個實體物件是哪一種物品 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Item")
	ERestaurantItem GetItem() const { return Item; }

	/** 改變物品種類（例如在砧板上把蔥切成蔥末、水槽把髒碗洗成乾淨的碗），會觸發 OnItemChanged */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Item")
	void SetItem(ERestaurantItem NewItem);

	/** 物品種類改變（例如換外觀 Mesh） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Item")
	FOnRestaurantItemTypeChanged OnItemChanged;

	/** 讀出任意 Actor 是什麼物品；Actor 是空的或沒有這個元件就回傳 None */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Item")
	static ERestaurantItem GetItemOfActor(const AActor* Actor);

	/** 找出 Actor 身上的物品標籤元件，沒有則 nullptr */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Item")
	static URestaurantItemComponent* FindItemComponent(const AActor* Actor);

protected:
	/** 在 Details 設定；執行中請用 SetItem 改 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Item")
	ERestaurantItem Item = ERestaurantItem::None;
};
