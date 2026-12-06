#include "Systems/OrderSubsystem.h"

#include "Systems/Customer.h"
#include "Systems/ItemNameLibrary.h"

#define LOCTEXT_NAMESPACE "RestaurantOrder"

bool UOrderSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UOrderSubsystem::AddOrder(ACustomer* Customer)
{
	if (!Customer || !Customer->HasOrdered())
	{
		return;
	}

	// 同一位客人只會有一張單
	RemoveOrder(Customer);

	FRestaurantOrder Order;
	Order.TableNumber = Customer->GetTableNumber();
	Order.Dish = Customer->GetOrderedDish();
	Order.DishName = Customer->GetOrderedDishName();
	Order.bWantsCoffee = Customer->WantsCoffee();
	Order.Customer = Customer;

	Orders.Add(Order);
	OnOrderAdded.Broadcast(Order);
}

void UOrderSubsystem::RemoveOrder(ACustomer* Customer)
{
	const int32 Index = Orders.IndexOfByPredicate([Customer](const FRestaurantOrder& Order)
	{
		return Order.Customer == Customer;
	});
	if (Index == INDEX_NONE)
	{
		return;
	}

	const FRestaurantOrder Removed = Orders[Index];
	Orders.RemoveAt(Index);
	OnOrderRemoved.Broadcast(Removed);
}

FText UOrderSubsystem::GetOrderText(const FRestaurantOrder& Order)
{
	const FText Coffee = Order.bWantsCoffee
		? FText::Format(LOCTEXT("WithCoffee", " + {0}"), UItemNameLibrary::GetItemDisplayName(ERestaurantItem::Coffee))
		: FText::GetEmpty();
	return FText::Format(LOCTEXT("OrderTicket", "{0} 號桌：{1}{2}"), FText::AsNumber(Order.TableNumber), Order.DishName, Coffee);
}

#undef LOCTEXT_NAMESPACE
