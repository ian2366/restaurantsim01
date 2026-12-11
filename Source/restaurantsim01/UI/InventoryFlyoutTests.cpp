// kuoyc：物品欄「等東西飛到才換」的自動化測試（#43）。
// 在 UE 裡：Tools → Session Frontend → Automation，搜尋「Restaurant.UI」執行。
// 建一個空的測試世界和一個物品欄，直接綁到 UInventoryBarWidget，不需要打開任何地圖。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UI/InventoryBarWidget.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"

namespace KuoycInventoryTests
{
	using E = ERestaurantItem;

	struct FKuoycTestWorld
	{
		UWorld* World = nullptr;

		FKuoycTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false);
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			if (!World->HasBegunPlay())
			{
				World->GetWorldSettings()->NotifyBeginPlay();
			}
		}

		~FKuoycTestWorld()
		{
			World->EndPlay(EEndPlayReason::Quit);
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(/*bInformEngineOfWorld*/ false);
		}
	};

	/** 測試世界裡的一個物品欄 + 綁好的物品欄 Widget */
	struct FKuoycInventoryRig
	{
		URestaurantInventoryComponent* Inventory = nullptr;
		UInventoryBarWidget* Widget = nullptr;

		explicit FKuoycInventoryRig(UWorld* World)
		{
			AActor* Owner = World->SpawnActor<AActor>();
			Inventory = NewObject<URestaurantInventoryComponent>(Owner, TEXT("Inventory"));
			Inventory->RegisterComponent(); // 已經開始遊戲的世界：註冊時會呼叫 BeginPlay，建立 5 格

			Widget = NewObject<UInventoryBarWidget>(Owner, TEXT("InventoryBar"));
			Widget->TakeWidget(); // 建立格子
			Widget->BindInventoryForTest(Inventory);
		}

		/** 下一幀（ExpectItemFlyout 只會退回「同一幀」剛換的格子） */
		static void NextFrame() { ++GFrameCounter; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKuoycInventoryFlyoutTest, "Restaurant.UI.InventoryFlyout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FKuoycInventoryFlyoutTest::RunTest(const FString& Parameters)
{
	// 不用 using namespace：Unity Build 會把別人的測試檔（也有 FTestWorld、E）跟這個檔案合在一起編譯，名稱會撞在一起
	using KuoycInventoryTests::FKuoycTestWorld;
	using KuoycInventoryTests::FKuoycInventoryRig;
	using E = ERestaurantItem;
	FKuoycTestWorld W;
	FKuoycInventoryRig Rig(W.World);
	UInventoryBarWidget* Bar = Rig.Widget;
	URestaurantInventoryComponent* Inv = Rig.Inventory;

	TestEqual(TEXT("Bound to the test inventory"), Bar->GetBoundInventory(), Inv);
	TestEqual(TEXT("5 slots"), Bar->GetSlotCount(), 5);

	// 1. 沒有飛入動畫：跟以前一樣馬上換、馬上彈
	FKuoycInventoryRig::NextFrame();
	Inv->AddItem(E::Egg);
	TestEqual(TEXT("No flyout: shows egg right away"), Bar->GetDisplayedItem(0), E::Egg);
	TestTrue(TEXT("No flyout: pops right away"), Bar->IsSlotPopping(0));
	Bar->TickHUD(1.f);

	// 2. 冰箱的順序：先 AddItem，同一幀才 Expect → 退回空格，飛到才換
	FKuoycInventoryRig::NextFrame();
	Inv->AddItem(E::Meat);
	TestEqual(TEXT("Fridge: inventory has meat in slot 2"), Inv->GetItemAt(1), E::Meat);
	Bar->ExpectItemFlyout(E::Meat, 4.f);
	TestEqual(TEXT("Fridge: slot 2 still looks empty"), Bar->GetDisplayedItem(1), E::None);
	TestTrue(TEXT("Fridge: slot 2 waits"), Bar->IsSlotWaitingForFlyout(1));
	TestFalse(TEXT("Fridge: no early pop"), Bar->IsSlotPopping(1));
	Bar->TickHUD(0.5f);
	TestEqual(TEXT("Fridge: still empty while flying"), Bar->GetDisplayedItem(1), E::None);
	Bar->NotifyItemFlyoutLanded(E::Meat);
	TestEqual(TEXT("Fridge: meat shows when it lands"), Bar->GetDisplayedItem(1), E::Meat);
	TestTrue(TEXT("Fridge: pops when it lands"), Bar->IsSlotPopping(1));
	TestFalse(TEXT("Fridge: done waiting"), Bar->IsSlotWaitingForFlyout(1));
	Bar->TickHUD(1.f);

	// 3. 砧板的順序：先 Expect，之後才把手上那格換成成品 → 先維持原本的蔥
	FKuoycInventoryRig::NextFrame();
	Inv->SetItemAt(2, E::Scallion);
	Bar->TickHUD(1.f);
	FKuoycInventoryRig::NextFrame();
	Bar->ExpectItemFlyout(E::ChoppedScallion, 4.f);
	TestEqual(TEXT("Chop: nothing changes before the inventory does"), Bar->GetDisplayedItem(2), E::Scallion);
	FKuoycInventoryRig::NextFrame();
	Inv->SetItemAt(2, E::ChoppedScallion);
	TestEqual(TEXT("Chop: still shows scallion"), Bar->GetDisplayedItem(2), E::Scallion);
	TestTrue(TEXT("Chop: slot 3 waits"), Bar->IsSlotWaitingForFlyout(2));
	Inv->AddItem(E::Rice); // 別的格子變動、整排重畫，等的那格不受影響
	TestEqual(TEXT("Chop: other changes don't end the wait"), Bar->GetDisplayedItem(2), E::Scallion);
	Bar->NotifyItemFlyoutLanded(E::ChoppedScallion);
	TestEqual(TEXT("Chop: chopped scallion shows when it lands"), Bar->GetDisplayedItem(2), E::ChoppedScallion);
	Bar->TickHUD(1.f);

	// 4. 保底：沒收到「飛到了」，超過時間也會換
	Inv->TakeItemAt(0);
	FKuoycInventoryRig::NextFrame();
	Bar->ExpectItemFlyout(E::Coffee, 2.f);
	Inv->AddItem(E::Coffee);
	TestEqual(TEXT("Timeout: coffee waits"), Bar->GetDisplayedItem(0), E::None);
	Bar->TickHUD(1.f);
	TestEqual(TEXT("Timeout: still waiting after 1 s"), Bar->GetDisplayedItem(0), E::None);
	Bar->TickHUD(1.5f);
	TestEqual(TEXT("Timeout: coffee shows after 2 s"), Bar->GetDisplayedItem(0), E::Coffee);
	TestFalse(TEXT("Timeout: done waiting"), Bar->IsSlotWaitingForFlyout(0));
	Bar->TickHUD(1.f);

	// 5. 等的時候那格被拿走：不等了，直接顯示現在的內容（空格）
	Inv->TakeItemAt(0);
	FKuoycInventoryRig::NextFrame();
	Bar->ExpectItemFlyout(E::Egg, 4.f);
	Inv->AddItem(E::Egg);
	TestTrue(TEXT("Taken: waits first"), Bar->IsSlotWaitingForFlyout(0));
	FKuoycInventoryRig::NextFrame();
	Inv->TakeItemAt(0);
	TestFalse(TEXT("Taken: stops waiting"), Bar->IsSlotWaitingForFlyout(0));
	TestEqual(TEXT("Taken: shows empty"), Bar->GetDisplayedItem(0), E::None);
	Bar->NotifyItemFlyoutLanded(E::Egg); // 晚到的通知不會出錯
	TestEqual(TEXT("Taken: late landing changes nothing"), Bar->GetDisplayedItem(0), E::None);

	// 6. 說了會飛但沒放進來（例如物品欄滿了）：過期後不影響之後的同一種東西
	FKuoycInventoryRig::NextFrame();
	Bar->ExpectItemFlyout(E::Egg, 1.f);
	Bar->TickHUD(1.5f);
	FKuoycInventoryRig::NextFrame();
	Inv->AddItem(E::Egg);
	TestEqual(TEXT("Expired: next egg shows right away"), Bar->GetDisplayedItem(0), E::Egg);
	TestFalse(TEXT("Expired: no wait"), Bar->IsSlotWaitingForFlyout(0));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
