// 測試用主控台指令（ian）。遊戲中按 ~ 打開主控台，輸入指令後按 Enter。全組都可以用。
// 用途：不用真的做菜，也能測試客人規則。
//
//   restaurant.Serve 1          幫 1 號桌上對的菜和咖啡（全部給齊）
//   restaurant.Serve 1 dish     只給菜（測試「只給一樣要繼續等」）
//   restaurant.Serve 1 coffee   只給咖啡
//   restaurant.WrongItem 2      給 2 號桌錯的菜
//   restaurant.RemoveBowl 1     拿走 1 號桌的髒碗
//   restaurant.LevelTime 30     這一關剩下的時間改成 30 秒
//   restaurant.Orders           列出點餐架上所有的單
//   restaurant.Status           顯示分數、剩下時間、排隊人數、結算統計、每張桌子的狀態
//   restaurant.GiveMe EggFriedRice  把一個物品放進玩家的物品欄（測試光線給東西）

#include "CoreMinimal.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Systems/Customer.h"
#include "Systems/CustomerSpawner.h"
#include "Systems/ItemNameLibrary.h"
#include "Systems/OrderSubsystem.h"
#include "Systems/RestaurantDebug.h"
#include "Systems/RestaurantLevelSubsystem.h"

namespace
{
	// 場景裡的第一個 CustomerSpawner
	ACustomerSpawner* FindSpawner(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<ACustomerSpawner> It(World); It; ++It)
		{
			return *It;
		}
		RestaurantDebug::Print(TEXT("No CustomerSpawner in this level"), FColor::Red);
		return nullptr;
	}

	// 從指令的第一個參數讀桌號（1 開始），找到那張桌子
	FCustomerSeat* FindSeat(const TArray<FString>& Args, UWorld* World, int32& OutTable)
	{
		ACustomerSpawner* Spawner = FindSpawner(World);
		if (!Spawner)
		{
			return nullptr;
		}
		OutTable = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
		if (!Spawner->Seats.IsValidIndex(OutTable - 1))
		{
			RestaurantDebug::Print(FString::Printf(TEXT("Table number must be 1 to %d"), Spawner->Seats.Num()), FColor::Red);
			return nullptr;
		}
		return &Spawner->Seats[OutTable - 1];
	}

	// 那張桌子上已經點好餐的客人
	ACustomer* FindOrderedCustomer(const TArray<FString>& Args, UWorld* World, int32& OutTable)
	{
		FCustomerSeat* Seat = FindSeat(Args, World, OutTable);
		if (!Seat)
		{
			return nullptr;
		}
		ACustomer* Customer = Seat->Occupant;
		if (!IsValid(Customer) || !Customer->HasOrdered())
		{
			RestaurantDebug::Print(FString::Printf(TEXT("Table %d has no customer with an order"), OutTable), FColor::Red);
			return nullptr;
		}
		return Customer;
	}

	FString ItemName(ERestaurantItem Item)
	{
		return UItemNameLibrary::GetItemCodeName(Item);
	}

	void Serve(const TArray<FString>& Args, UWorld* World)
	{
		int32 Table = 0;
		ACustomer* Customer = FindOrderedCustomer(Args, World, Table);
		if (!Customer)
		{
			return;
		}

		const FString What = Args.Num() > 1 ? Args[1].ToLower() : TEXT("all");
		const ERestaurantItem Dish = Customer->GetOrderedDish();
		const bool bWantsCoffee = Customer->WantsCoffee();

		if (What == TEXT("all") || What == TEXT("dish"))
		{
			RestaurantDebug::Print(FString::Printf(TEXT("[cmd] Give %s to table %d"), *ItemName(Dish), Table), FColor::Silver);
			Customer->ReceiveItem(Dish);
		}
		// 客人收到菜就離開的話（沒點咖啡），不能再給咖啡
		if ((What == TEXT("all") || What == TEXT("coffee")) && IsValid(Customer) && !Customer->IsLeaving() && !Customer->IsEating())
		{
			if (bWantsCoffee || What == TEXT("coffee"))
			{
				RestaurantDebug::Print(FString::Printf(TEXT("[cmd] Give Coffee to table %d"), Table), FColor::Silver);
				Customer->ReceiveItem(ERestaurantItem::Coffee);
			}
		}
	}

	void WrongItem(const TArray<FString>& Args, UWorld* World)
	{
		int32 Table = 0;
		ACustomer* Customer = FindOrderedCustomer(Args, World, Table);
		if (!Customer)
		{
			return;
		}
		// 挑一道客人沒點的菜
		const ERestaurantItem Wrong = Customer->GetOrderedDish() == ERestaurantItem::Salad ? ERestaurantItem::EggFriedRice : ERestaurantItem::Salad;
		RestaurantDebug::Print(FString::Printf(TEXT("[cmd] Give WRONG item %s to table %d"), *ItemName(Wrong), Table), FColor::Silver);
		Customer->ReceiveItem(Wrong);
	}

	void RemoveBowl(const TArray<FString>& Args, UWorld* World)
	{
		int32 Table = 0;
		FCustomerSeat* Seat = FindSeat(Args, World, Table);
		if (!Seat)
		{
			return;
		}
		if (!IsValid(Seat->DirtyBowl))
		{
			RestaurantDebug::Print(FString::Printf(TEXT("Table %d has no dirty bowl"), Table), FColor::Red);
			return;
		}
		RestaurantDebug::Print(FString::Printf(TEXT("[cmd] Remove dirty bowl from table %d"), Table), FColor::Silver);
		Seat->DirtyBowl->Destroy(); // Spawner 會收到通知，座位空出來
	}

	void LevelTime(const TArray<FString>& Args, UWorld* World)
	{
		URestaurantLevelSubsystem* Level = World ? World->GetSubsystem<URestaurantLevelSubsystem>() : nullptr;
		if (!Level || !Level->IsPlaying() || Args.Num() == 0)
		{
			RestaurantDebug::Print(TEXT("Usage: restaurant.LevelTime <seconds> (level must be playing)"), FColor::Red);
			return;
		}
		const float Seconds = FCString::Atof(*Args[0]);
		Level->SetRemainingTime(Seconds);
		RestaurantDebug::Print(FString::Printf(TEXT("[cmd] Level time left: %.0f seconds"), Seconds), FColor::Silver);
	}

	void Orders(const TArray<FString>& Args, UWorld* World)
	{
		UOrderSubsystem* OrderSys = World ? World->GetSubsystem<UOrderSubsystem>() : nullptr;
		if (!OrderSys)
		{
			return;
		}
		const TArray<FRestaurantOrder> Active = OrderSys->GetActiveOrders();
		RestaurantDebug::Print(FString::Printf(TEXT("Order rail: %d ticket(s)"), Active.Num()), FColor::White);
		for (const FRestaurantOrder& Order : Active)
		{
			RestaurantDebug::Print(FString::Printf(TEXT("  Table %d: %s%s"), Order.TableNumber,
				*ItemName(Order.Dish), Order.bWantsCoffee ? TEXT(" + Coffee") : TEXT("")), FColor::White);
			// 點餐單上真正的中文文字只印在 Output Log（畫面上的字型不一定有中文）
			UE_LOG(LogTemp, Log, TEXT("[Restaurant]   %s"), *UOrderSubsystem::GetOrderText(Order).ToString());
		}
	}

	void Status(const TArray<FString>& Args, UWorld* World)
	{
		URestaurantLevelSubsystem* Level = World ? World->GetSubsystem<URestaurantLevelSubsystem>() : nullptr;
		ACustomerSpawner* Spawner = FindSpawner(World);
		if (!Level || !Spawner)
		{
			return;
		}
		RestaurantDebug::Print(FString::Printf(TEXT("Rating %d | Time left %.0f s | %s | Queue %d / %d"),
			Level->GetRating(), Level->GetRemainingTime(),
			*UEnum::GetDisplayValueAsText(Level->GetLevelState()).ToString(),
			Spawner->GetQueueLength(), Spawner->MaxQueueLength), FColor::White);
		RestaurantDebug::Print(FString::Printf(TEXT("Stats: served %d | ran out %d | wrong item %d | knocked out %d | %.0f s played"),
			Level->GetServedCount(), Level->GetRanOutCount(), Level->GetWrongItemCount(), Level->GetKilledCount(),
			Level->GetElapsedTime()), FColor::White);

		for (int32 i = 0; i < Spawner->Seats.Num(); ++i)
		{
			const FCustomerSeat& Seat = Spawner->Seats[i];
			FString State = TEXT("empty");
			if (IsValid(Seat.Occupant))
			{
				const ACustomer* C = Seat.Occupant;
				State = C->IsEating() ? TEXT("eating")
				: C->HasOrdered()
					? FString::Printf(TEXT("%s (patience %.0f s, %.0f%%), wants %s%s"), *UEnum::GetDisplayValueAsText(C->GetMood()).ToString(),
						C->GetRemainingPatience(), C->GetPatienceRatio() * 100.f,
						*ItemName(C->GetOrderedDish()), C->WantsCoffee() ? TEXT(" + Coffee") : TEXT(""))
					: TEXT("seated, not ordered yet");
			}
			else if (IsValid(Seat.DirtyBowl))
			{
				State = TEXT("dirty bowl (blocked)");
			}
			RestaurantDebug::Print(FString::Printf(TEXT("  Table %d: %s"), i + 1, *State), FColor::White);
		}
	}

	void GiveMe(const TArray<FString>& Args, UWorld* World)
	{
		const UEnum* ItemEnum = StaticEnum<ERestaurantItem>();
		const int64 Value = Args.Num() > 0 ? ItemEnum->GetValueByNameString(Args[0]) : INDEX_NONE;
		if (Value == INDEX_NONE || Value == static_cast<int64>(ERestaurantItem::None))
		{
			RestaurantDebug::Print(TEXT("Usage: restaurant.GiveMe <Item>, e.g. EggFriedRice, Coffee, Salad"), FColor::Red);
			return;
		}
		APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
		URestaurantInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
		if (!Inventory)
		{
			RestaurantDebug::Print(TEXT("Player has no inventory (is the pawn BP_RestaurantPawn?)"), FColor::Red);
			return;
		}
		const ERestaurantItem Item = static_cast<ERestaurantItem>(Value);
		if (!Inventory->AddItem(Item))
		{
			RestaurantDebug::Print(TEXT("Inventory is full"), FColor::Red);
			return;
		}
		RestaurantDebug::Print(FString::Printf(TEXT("[cmd] Added %s to inventory"), *ItemName(Item)), FColor::Silver);
	}

	// 向 UE 註冊指令（程式載入時自動執行）
	FAutoConsoleCommandWithWorldAndArgs GServeCmd(TEXT("restaurant.Serve"),
		TEXT("restaurant.Serve <table> [dish|coffee]: give the ordered items to a table"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Serve));
	FAutoConsoleCommandWithWorldAndArgs GWrongCmd(TEXT("restaurant.WrongItem"),
		TEXT("restaurant.WrongItem <table>: give a wrong dish to a table"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WrongItem));
	FAutoConsoleCommandWithWorldAndArgs GBowlCmd(TEXT("restaurant.RemoveBowl"),
		TEXT("restaurant.RemoveBowl <table>: remove the dirty bowl from a table"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RemoveBowl));
	FAutoConsoleCommandWithWorldAndArgs GTimeCmd(TEXT("restaurant.LevelTime"),
		TEXT("restaurant.LevelTime <seconds>: set the time left in this level"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LevelTime));
	FAutoConsoleCommandWithWorldAndArgs GOrdersCmd(TEXT("restaurant.Orders"),
		TEXT("restaurant.Orders: list all order tickets"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Orders));
	FAutoConsoleCommandWithWorldAndArgs GStatusCmd(TEXT("restaurant.Status"),
		TEXT("restaurant.Status: show rating, time, queue and tables"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Status));
	FAutoConsoleCommandWithWorldAndArgs GGiveMeCmd(TEXT("restaurant.GiveMe"),
		TEXT("restaurant.GiveMe <Item>: put an item (e.g. EggFriedRice) into the player's inventory"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&GiveMe));
}
