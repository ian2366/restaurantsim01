// 訂單系統（ian）：記錄目前所有客人點的餐，給「點餐架」和「點餐單」用。WorldSubsystem，不用放到場景裡。
// 客人點餐時自動加一張單，客人離開（吃完、等不及、給錯、被打死）時自動拿掉。
//
// 點餐架怎麼用（藍圖，做點餐架的人照這個接）：
//   1. Get OrderSubsystem → 綁定 OnOrderAdded / OnOrderRemoved
//   2. OnOrderAdded：在點餐架上生成一張點餐單，文字用 GetOrderText(Order)，例如「2 號桌：蛋炒飯 + 咖啡」
//   3. OnOrderRemoved：用 Order.Customer 找到那張單，拿掉
//   GetActiveOrders 會依點餐順序回傳目前所有的單（最早的在最前面）。
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/RestaurantTypes.h"
#include "OrderSubsystem.generated.h"

class ACustomer;

// 一張點餐單
USTRUCT(BlueprintType)
struct RESTAURANTSIM01_API FRestaurantOrder
{
	GENERATED_BODY()

	// 幾號桌（從 1 開始）
	UPROPERTY(BlueprintReadOnly, Category = "Order")
	int32 TableNumber = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Order")
	ERestaurantItem Dish = ERestaurantItem::None;

	// 菜的中文名稱
	UPROPERTY(BlueprintReadOnly, Category = "Order")
	FText DishName;

	UPROPERTY(BlueprintReadOnly, Category = "Order")
	bool bWantsCoffee = false;

	// 點這張單的客人（用來找到對應的單）
	UPROPERTY(BlueprintReadOnly, Category = "Order")
	TObjectPtr<ACustomer> Customer = nullptr;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRestaurantOrderChanged, const FRestaurantOrder&, Order);

UCLASS()
class RESTAURANTSIM01_API UOrderSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// 客人點餐時呼叫（ACustomer 會自己叫，不用手動）
	void AddOrder(ACustomer* Customer);

	// 客人離開時呼叫（ACustomer 會自己叫，不用手動）。這位客人沒有單的話什麼都不做。
	void RemoveOrder(ACustomer* Customer);

	// 目前所有的點餐單，依點餐順序
	UFUNCTION(BlueprintPure, Category = "Restaurant|Order")
	TArray<FRestaurantOrder> GetActiveOrders() const { return Orders; }

	// 點餐單上的文字，例如「2 號桌：蛋炒飯 + 咖啡」
	UFUNCTION(BlueprintPure, Category = "Restaurant|Order")
	static FText GetOrderText(const FRestaurantOrder& Order);

	// 新的點餐單（點餐架生成一張單）
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Order")
	FOnRestaurantOrderChanged OnOrderAdded;

	// 點餐單拿掉（客人離開了）
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Order")
	FOnRestaurantOrderChanged OnOrderRemoved;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY()
	TArray<FRestaurantOrder> Orders;
};
