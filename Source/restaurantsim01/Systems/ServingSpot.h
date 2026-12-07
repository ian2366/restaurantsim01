// 上菜點（ian）：每個座位前的桌面。把食物「放到桌上」就等於交給這桌的客人。
// CustomerSpawner 開始遊戲時會在每個座位的 TablePoint 自動生成一個，場景裡不用另外放。
//
// 現在（物品欄版）：
//   右手光線指著客人面前的桌面、按扳機（鍵盤 E）→ 物品欄目前選的那格放到桌上 = 給客人。
//   給對 → 桌上出現那道菜（先用彩色圓柱代替），客人吃完離開後換成髒碗。給錯 → 扣分、客人離開，東西留在手上。
//   只有「客人點好餐、還在等」的時候光線才指得到這裡，其他時候光線會穿過去（才拿得到桌上的髒碗）。
//
// 之後（實體食物版，等 alex 的共用物品標籤和 neil 的抓取）：
//   玩家抓著做好的食物、在桌上放開時，呼叫這裡的 PlaceItem(那個食物是什麼)。回傳 true 就把實體食物吸附到
//   GetPlaceLocation() 或直接 Destroy（桌上會自己顯示那道菜）；回傳 false 就不要吸附。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "Systems/Customer.h"
#include "ServingSpot.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UCLASS()
class RESTAURANTSIM01_API AServingSpot : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	AServingSpot();

	// 由 CustomerSpawner 呼叫：這桌坐了哪位客人
	UFUNCTION(BlueprintCallable, Category = "Restaurant|ServingSpot")
	void SetCustomer(ACustomer* InCustomer);

	UFUNCTION(BlueprintPure, Category = "Restaurant|ServingSpot")
	ACustomer* GetCustomer() const { return Customer; }

	// 這個東西現在能不能放上來（有客人、點好餐、還沒開始吃、是食物）
	UFUNCTION(BlueprintPure, Category = "Restaurant|ServingSpot")
	bool CanPlaceItem(ERestaurantItem Item) const;

	// 把東西放到桌上 = 交給客人。回傳 true 表示客人收下了。
	// 給錯的話客人會扣分離開，回傳 false（東西不要吸附，留在玩家手上）。
	UFUNCTION(BlueprintCallable, Category = "Restaurant|ServingSpot")
	bool PlaceItem(ERestaurantItem Item);

	// 菜放在桌上的位置（實體食物吸附用）
	UFUNCTION(BlueprintPure, Category = "Restaurant|ServingSpot")
	FVector GetPlaceLocation() const;

	// ---- IRestaurantInteractable（alex 的互動介面）----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

	// 光線指的範圍（看不見）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|ServingSpot")
	TObjectPtr<UBoxComponent> Area;

	// 桌上的菜（替代品：扁圓柱，顏色依菜不同）。之後換成 alex 的物品外觀表／rayyo 的模型。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|ServingSpot")
	TObjectPtr<UStaticMeshComponent> DishMesh;

	// 桌上的咖啡（替代品：細圓柱）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|ServingSpot")
	TObjectPtr<UStaticMeshComponent> CoffeeMesh;

private:
	UFUNCTION()
	void HandleOrdered(ACustomer* InCustomer, ERestaurantItem Dish, bool bWantsCoffee);

	UFUNCTION()
	void HandleItemReceived(ACustomer* InCustomer, ERestaurantItem Item);

	UFUNCTION()
	void HandleCustomerLeft(ACustomer* InCustomer, ECustomerLeaveReason Reason);

	void ClearTable();
	void UpdatePointerCollision();
	static void SetPlaceholderColor(UStaticMeshComponent* Mesh, const FLinearColor& Color);

	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|ServingSpot")
	TObjectPtr<ACustomer> Customer;
};
