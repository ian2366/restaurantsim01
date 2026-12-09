// neil 的互動站自動化測試。在 UE 裡：Tools → Session Frontend → Automation，搜尋「Restaurant.Neil」執行。
// 每個測試都建一個空的測試世界、生成站台、直接呼叫互動介面，不需要打開任何地圖。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Interaction/AssemblyStation.h"
#include "Interaction/BloodStain.h"
#include "Interaction/CleaningToolStand.h"
#include "Interaction/FoodProcessorStation.h"
#include "Interaction/ItemFlyout.h"
#include "Interaction/DispenseFeedbackComponent.h"
#include "Interaction/NeilItemVisuals.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/Paths.h"

#define NEIL_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace NeilTests
{
	using E = ERestaurantItem;

	/** 測試用的空世界，離開作用域時自動清掉 */
	struct FTestWorld
	{
		UWorld* World = nullptr;

		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld*/ false);
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			// 測試世界沒有 GameMode，引擎不會發「開始遊戲」通知，生成的 Actor 就不會 BeginPlay（也不會 Tick）。
			// 真正的遊戲由 GameMode 發這個通知；這裡手動補上。
			if (!World->HasBegunPlay())
			{
				World->GetWorldSettings()->NotifyBeginPlay();
			}
		}

		~FTestWorld()
		{
			World->EndPlay(EEndPlayReason::Quit);
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(/*bInformEngineOfWorld*/ false);
		}

		template <typename T>
		T* Spawn()
		{
			return World->SpawnActor<T>();
		}

		/** 直接驅動某個 Actor 的 Tick（測試世界的排程和真正遊戲不同，邏輯測試不依賴它；真正的 Tick 在 PIE 驗證） */
		static void TickActor(AActor* Actor, float Seconds, int32 Steps = 10)
		{
			for (int32 i = 0; i < Steps && IsValid(Actor) && Actor->IsActorTickEnabled(); ++i)
			{
				Actor->Tick(Seconds / Steps);
			}
		}
	};


	/** 載入藍圖類別（例如 /Game/Interaction/BP_Sink），在測試世界生成 */
	template <typename T>
	T* SpawnBlueprint(FTestWorld& W, const TCHAR* AssetPath)
	{
		const FString ClassPath = FString::Printf(TEXT("%s.%s_C"), AssetPath, *FPaths::GetBaseFilename(AssetPath));
		UClass* Class = LoadClass<T>(nullptr, *ClassPath);
		return Class ? W.World->SpawnActor<T>(Class) : nullptr;
	}

	/** 依名字找藍圖裡的元件 */
	USceneComponent* FindComp(AActor* Actor, const TCHAR* CompName)
	{
		TArray<USceneComponent*> Comps;
		Actor->GetComponents<USceneComponent>(Comps);
		for (USceneComponent* C : Comps)
		{
			if (C->GetName() == CompName)
			{
				return C;
			}
		}
		return nullptr;
	}

	bool Visible(AActor* Actor, const TCHAR* CompName)
	{
		USceneComponent* C = FindComp(Actor, CompName);
		return C && C->IsVisible();
	}

	FString Name(E Item)
	{
		return StaticEnum<E>()->GetNameStringByValue(static_cast<int64>(Item));
	}
}

using namespace NeilTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilCuttingBoardTest, "Restaurant.Neil.CuttingBoard", NEIL_TEST_FLAGS)
bool FNeilCuttingBoardTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AFoodProcessorStation* Board = W.Spawn<AFoodProcessorStation>();
	Board->Kind = EFoodProcessKind::Chop;
	Board->ActionsRequired = 3;

	TestFalse(TEXT("Empty hand cannot chop"), IRestaurantInteractable::Execute_CanInteract(Board, nullptr, E::None));
	TestFalse(TEXT("Egg cannot be chopped"), IRestaurantInteractable::Execute_CanInteract(Board, nullptr, E::Egg));
	TestTrue(TEXT("Scallion can be chopped"), IRestaurantInteractable::Execute_CanInteract(Board, nullptr, E::Scallion));

	TestEqual(TEXT("Chop 1 keeps scallion"), Name(IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion)), Name(E::Scallion));
	TestEqual(TEXT("Chop 2 keeps scallion"), Name(IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion)), Name(E::Scallion));
	TestEqual(TEXT("Progress after 2 chops"), Board->GetProgress(), 2);
	TestEqual(TEXT("Chop 3 gives chopped scallion"), Name(IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion)), Name(E::ChoppedScallion));
	TestEqual(TEXT("Progress resets after done"), Board->GetProgress(), 0);
	TestEqual(TEXT("Nothing in progress after done"), Name(Board->GetInProgressItem()), Name(E::None));
	FTestWorld::TickActor(Board, 1.5f, 90);
	TestFalse(TEXT("Board stops ticking after the chop animation"), Board->IsActorTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilSinkTest, "Restaurant.Neil.Sink", NEIL_TEST_FLAGS)
bool FNeilSinkTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AFoodProcessorStation* Sink = W.Spawn<AFoodProcessorStation>();
	Sink->Kind = EFoodProcessKind::Wash;
	Sink->ActionsRequired = 1;

	TestFalse(TEXT("Scallion is not washed"), IRestaurantInteractable::Execute_CanInteract(Sink, nullptr, E::Scallion));
	TestEqual(TEXT("Vegetable -> washed vegetable"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Vegetable)), Name(E::WashedVegetable));
	TestFalse(TEXT("Sink does not take bowls (#31)"), IRestaurantInteractable::Execute_CanInteract(Sink, nullptr, E::DirtyBowl));
	TestEqual(TEXT("Dirty bowl unchanged"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::DirtyBowl)), Name(E::DirtyBowl));
	TestEqual(TEXT("Egg unchanged"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Egg)), Name(E::Egg));
	FTestWorld::TickActor(Sink, 1.5f, 90);
	TestFalse(TEXT("Sink stops ticking after the wash animation"), Sink->IsActorTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilAssemblyTest, "Restaurant.Neil.Assembly", NEIL_TEST_FLAGS)
bool FNeilAssemblyTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AAssemblyStation* Station = W.Spawn<AAssemblyStation>();

	// 生的蔥、菜不能直接放
	TestFalse(TEXT("Raw scallion rejected"), IRestaurantInteractable::Execute_CanInteract(Station, nullptr, E::Scallion));
	TestFalse(TEXT("Raw vegetable rejected"), IRestaurantInteractable::Execute_CanInteract(Station, nullptr, E::Vegetable));
	TestFalse(TEXT("Empty station, empty hand: nothing to take"), IRestaurantInteractable::Execute_CanInteract(Station, nullptr, E::None));

	// 蛋炒飯：蛋、蔥末、飯（順序不拘）
	TestEqual(TEXT("Put rice -> hand empty"), Name(IRestaurantInteractable::Execute_Interact(Station, nullptr, E::Rice)), Name(E::None));
	TestFalse(TEXT("Rice + coffee impossible"), Station->CanAccept(E::Coffee));
	TestEqual(TEXT("Put scallion"), Name(IRestaurantInteractable::Execute_Interact(Station, nullptr, E::ChoppedScallion)), Name(E::None));
	TestFalse(TEXT("Rice + scallion + meat is no recipe"), Station->CanAccept(E::Meat));
	IRestaurantInteractable::Execute_Interact(Station, nullptr, E::Egg);
	TestEqual(TEXT("Egg fried rice assembled"), Name(Station->GetReadyDish()), Name(E::EggFriedRice));
	TestEqual(TEXT("Ingredients consumed"), Station->GetContents().Num(), 0);
	TestFalse(TEXT("Cannot add while dish is waiting"), Station->CanAccept(E::Egg));
	TestEqual(TEXT("Take the dish"), Name(IRestaurantInteractable::Execute_Interact(Station, nullptr, E::None)), Name(E::EggFriedRice));
	TestEqual(TEXT("Dish gone after taking"), Name(Station->GetReadyDish()), Name(E::None));

	// 放錯可以拿回來
	IRestaurantInteractable::Execute_Interact(Station, nullptr, E::Meat);
	TestEqual(TEXT("Take back last ingredient"), Name(IRestaurantInteractable::Execute_Interact(Station, nullptr, E::None)), Name(E::Meat));
	TestEqual(TEXT("Empty again"), Station->GetContents().Num(), 0);

	// 沙拉：洗過的菜、醬（兩樣就完成）
	IRestaurantInteractable::Execute_Interact(Station, nullptr, E::Sauce);
	IRestaurantInteractable::Execute_Interact(Station, nullptr, E::WashedVegetable);
	TestEqual(TEXT("Salad assembled from 2 items"), Name(Station->GetReadyDish()), Name(E::Salad));

	FTestWorld::TickActor(Station, 0.5f);
	TestFalse(TEXT("Assembly stops ticking after the pop"), Station->IsActorTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilBloodStainTest, "Restaurant.Neil.BloodStain", NEIL_TEST_FLAGS)
bool FNeilBloodStainTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	TestTrue(TEXT("Test world has begun play"), W.World->HasBegunPlay());
	ABloodStain* Stain = W.Spawn<ABloodStain>();
	TestTrue(TEXT("Stain got BeginPlay"), Stain->HasActorBegunPlay());

	TestFalse(TEXT("Empty hand cannot clean"), IRestaurantInteractable::Execute_CanInteract(Stain, nullptr, E::None));
	TestFalse(TEXT("Dish cannot clean"), IRestaurantInteractable::Execute_CanInteract(Stain, nullptr, E::Salad));
	TestTrue(TEXT("Cleaning tool can clean"), IRestaurantInteractable::Execute_CanInteract(Stain, nullptr, E::CleaningTool));
	TestEqual(TEXT("Tool stays in hand"), Name(IRestaurantInteractable::Execute_Interact(Stain, nullptr, E::CleaningTool)), Name(E::CleaningTool));
	TestTrue(TEXT("Cleaning started"), Stain->IsBeingCleaned());
	TestFalse(TEXT("Cannot clean twice"), IRestaurantInteractable::Execute_CanInteract(Stain, nullptr, E::CleaningTool));

	const float ScaleBefore = Stain->GetActorScale3D().X;
	FTestWorld::TickActor(Stain, 0.2f, 4);
	TestTrue(TEXT("Still there after 0.2 s"), IsValid(Stain));
	TestTrue(TEXT("Shrinking while cleaning"), Stain->GetActorScale3D().X < ScaleBefore * 0.8f);
	FTestWorld::TickActor(Stain, 0.5f, 10);
	TestFalse(TEXT("Gone after 0.7 s"), IsValid(Stain));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilCleaningToolStandTest, "Restaurant.Neil.CleaningToolStand", NEIL_TEST_FLAGS)
bool FNeilCleaningToolStandTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	ACleaningToolStand* Stand = W.Spawn<ACleaningToolStand>();

	TestTrue(TEXT("Starts with tool"), Stand->HasTool());
	TestFalse(TEXT("Cannot take with full hand"), IRestaurantInteractable::Execute_CanInteract(Stand, nullptr, E::Egg));
	TestEqual(TEXT("Take tool"), Name(IRestaurantInteractable::Execute_Interact(Stand, nullptr, E::None)), Name(E::CleaningTool));
	TestFalse(TEXT("Tool gone"), Stand->HasTool());
	TestFalse(TEXT("Nothing more to take"), IRestaurantInteractable::Execute_CanInteract(Stand, nullptr, E::None));
	TestEqual(TEXT("Return tool"), Name(IRestaurantInteractable::Execute_Interact(Stand, nullptr, E::CleaningTool)), Name(E::None));
	TestTrue(TEXT("Tool back"), Stand->HasTool());
	return true;
}

// ---- 藍圖測試：載入真正的 BP，確認外觀元件（Tag）有照互動切換 ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilSinkBlueprintTest, "Restaurant.Neil.Blueprint.Sink", NEIL_TEST_FLAGS)
bool FNeilSinkBlueprintTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AFoodProcessorStation* Sink = SpawnBlueprint<AFoodProcessorStation>(W, TEXT("/Game/Interaction/BP_Sink"));
	if (!TestNotNull(TEXT("BP_Sink loads"), Sink)) return false;
	TestTrue(TEXT("Kind is Wash"), Sink->Kind == EFoodProcessKind::Wash);
	TestFalse(TEXT("Nothing in sink at start"), Sink->ItemDisplay->IsVisible());
	TestFalse(TEXT("Water stream off at start"), Visible(Sink, TEXT("WaterStream")));

	TestEqual(TEXT("Scrub 1 keeps vegetable"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Vegetable)), Name(E::Vegetable));
	TestTrue(TEXT("Vegetable shows in sink"), Sink->ItemDisplay->IsVisible());
	TestTrue(TEXT("Vegetable uses the art mesh"), Sink->ItemDisplay->GetStaticMesh() == UNeilItemVisuals::GetItemMesh(E::Vegetable));
	TestTrue(TEXT("Water runs during action"), Visible(Sink, TEXT("WaterStream")));
	FTestWorld::TickActor(Sink, 1.5f, 90);
	TestFalse(TEXT("Water stops after action"), Visible(Sink, TEXT("WaterStream")));
	TestEqual(TEXT("Scrub 2 -> washed"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Vegetable)), Name(E::WashedVegetable));
	FTestWorld::TickActor(Sink, 1.5f, 90);
	TestFalse(TEXT("Vegetable gone when done"), Sink->ItemDisplay->IsVisible());

	IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::DirtyBowl);
	TestFalse(TEXT("Bowl never shows in sink"), Sink->ItemDisplay->IsVisible());
	return true;
}

namespace NeilTests
{
	int32 CountFlyouts(UWorld* World)
	{
		int32 Count = 0;
		for (TActorIterator<AItemFlyout> It(World); It; ++It)
		{
			++Count;
		}
		return Count;
	}

	void TickDispenser(UDispenseFeedbackComponent* Comp, float Seconds, int32 Steps)
	{
		for (int32 i = 0; i < Steps && Comp->IsComponentTickEnabled(); ++i)
		{
			Comp->TickComponent(Seconds / Steps, LEVELTICK_All, nullptr);
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilCoffeeDispenseTest, "Restaurant.Neil.Blueprint.CoffeeDispense", NEIL_TEST_FLAGS)
bool FNeilCoffeeDispenseTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AActor* Machine = SpawnBlueprint<AActor>(W, TEXT("/Game/Interaction/BP_CoffeeMachine"));
	if (!TestNotNull(TEXT("BP_CoffeeMachine loads"), Machine)) return false;
	UDispenseFeedbackComponent* Dispenser = Machine->FindComponentByClass<UDispenseFeedbackComponent>();
	if (!TestNotNull(TEXT("Coffee machine has Dispense Feedback"), Dispenser)) return false;
	TestTrue(TEXT("Coffee pours for a while"), Dispenser->PourDuration > 0.3f);
	TestFalse(TEXT("No coffee stream at start"), Visible(Machine, TEXT("PourStream")));
	USceneComponent* Surface = FindComp(Machine, TEXT("CupCoffee"));
	if (!TestNotNull(TEXT("Cup coffee surface exists"), Surface)) return false;
	const float EmptyZ = Surface->GetRelativeLocation().Z;
	const float EmptyX = Surface->GetRelativeScale3D().X;

	Dispenser->Dispense(E::Coffee, nullptr, nullptr);
	TickDispenser(Dispenser, 0.1f + Dispenser->PourDuration * 0.5f, 20);
	TestTrue(TEXT("Coffee stream while pouring"), Visible(Machine, TEXT("PourStream")));
	TestTrue(TEXT("Coffee fills the cup"), Surface->GetRelativeLocation().Z > EmptyZ + 0.01f || Surface->GetRelativeScale3D().X > EmptyX * 1.2f);
	TestEqual(TEXT("Cup not flying yet"), CountFlyouts(W.World), 0);

	TickDispenser(Dispenser, Dispenser->PourDuration * 0.5f + 0.05f, 20);
	TestFalse(TEXT("Stream stops"), Visible(Machine, TEXT("PourStream")));
	TestFalse(TEXT("Cup leaves the tray"), Visible(Machine, TEXT("Cup")));
	TestEqual(TEXT("Coffee flies to the player"), CountFlyouts(W.World), 1);

	TickDispenser(Dispenser, Dispenser->RespawnDelay + 0.5f, 60);
	TestTrue(TEXT("Next empty cup appears"), Visible(Machine, TEXT("Cup")));
	TestTrue(TEXT("Next cup is empty"), FMath::IsNearlyEqual(Surface->GetRelativeLocation().Z, EmptyZ, 0.01f) && FMath::IsNearlyEqual(Surface->GetRelativeScale3D().X, EmptyX, 0.001f));
	TestTrue(TEXT("Machine back to normal size"), Machine->GetRootComponent()->GetRelativeScale3D().Equals(FVector::OneVector, 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFridgeDispenseTest, "Restaurant.Neil.Blueprint.FridgeDispense", NEIL_TEST_FLAGS)
bool FNeilFridgeDispenseTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AActor* Fridge = SpawnBlueprint<AActor>(W, TEXT("/Game/Interaction/BP_Fridge"));
	if (!TestNotNull(TEXT("BP_Fridge loads"), Fridge)) return false;
	UDispenseFeedbackComponent* Dispenser = Fridge->FindComponentByClass<UDispenseFeedbackComponent>();
	if (!TestNotNull(TEXT("Fridge has Dispense Feedback"), Dispenser)) return false;
	USceneComponent* EggButton = FindComp(Fridge, TEXT("Glow_Egg"));
	if (!TestNotNull(TEXT("Egg button exists"), EggButton)) return false;

	USceneComponent* Root = Fridge->GetRootComponent();
	const FVector RootLoc = Root->GetRelativeLocation();
	const FRotator RootRot = Root->GetRelativeRotation();
	const FVector ButtonLoc = EggButton->GetRelativeLocation();

	Dispenser->Dispense(E::Egg, nullptr, EggButton);
	TickDispenser(Dispenser, 0.06f, 4);
	TestTrue(TEXT("Egg button pressed in"), EggButton->GetRelativeLocation().X < ButtonLoc.X - 0.5f);
	TestTrue(TEXT("Fridge squashes (hiccup)"), Root->GetRelativeScale3D().Z < 0.99f);
	TickDispenser(Dispenser, 0.09f, 6);
	TestEqual(TEXT("Egg pops out right away"), CountFlyouts(W.World), 1);
	TickDispenser(Dispenser, 0.12f, 8);
	TestTrue(TEXT("Fridge hops"), Root->GetRelativeLocation().Z > RootLoc.Z + 1.f);
	TickDispenser(Dispenser, 2.f, 60);
	TestTrue(TEXT("Fridge back to normal size"), Root->GetRelativeScale3D().Equals(FVector::OneVector, 0.001f));
	TestTrue(TEXT("Fridge back on the floor"), Root->GetRelativeLocation().Equals(RootLoc, 0.001f));
	TestTrue(TEXT("Fridge upright again"), Root->GetRelativeRotation().Equals(RootRot, 0.01f));
	TestTrue(TEXT("Egg button back in place"), EggButton->GetRelativeLocation().Equals(ButtonLoc, 0.001f));
	TestFalse(TEXT("Dispenser idle again"), Dispenser->IsBusy());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilBoardBlueprintTest, "Restaurant.Neil.Blueprint.CuttingBoard", NEIL_TEST_FLAGS)
bool FNeilBoardBlueprintTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AFoodProcessorStation* Board = SpawnBlueprint<AFoodProcessorStation>(W, TEXT("/Game/Interaction/BP_CuttingBoard"));
	if (!TestNotNull(TEXT("BP_CuttingBoard loads"), Board)) return false;
	TestTrue(TEXT("Kind is Chop"), Board->Kind == EFoodProcessKind::Chop);
	TestFalse(TEXT("Nothing on board at start"), Board->ItemDisplay->IsVisible());
	TestFalse(TEXT("No chopped pile at start"), Board->ResultPile->IsVisible());

	USceneComponent* Blade = FindComp(Board, TEXT("KnifeBlade"));
	if (!TestNotNull(TEXT("Knife exists"), Blade)) return false;
	const float BladeZ = Blade->GetRelativeLocation().Z;

	// 第 1 刀：蔥出現（rayyo 的模型），刀剁下去，旁邊出現一點蔥末
	IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion);
	TestTrue(TEXT("Scallion on board while chopping"), Board->ItemDisplay->IsVisible());
	TestTrue(TEXT("Scallion uses the art mesh"), Board->ItemDisplay->GetStaticMesh() == UNeilItemVisuals::GetItemMesh(E::Scallion));
	const FVector FullScale = Board->ItemDisplay->GetRelativeScale3D();
	FTestWorld::TickActor(Board, Board->ActionAnimDuration * 0.5f, 1);
	TestTrue(TEXT("Knife goes down mid-chop"), Blade->GetRelativeLocation().Z < BladeZ - 3.f);
	TestTrue(TEXT("Chopped pile appears after the first cut"), Board->ResultPile->IsVisible());
	FTestWorld::TickActor(Board, 1.5f, 90);
	TestTrue(TEXT("Knife back up after chop"), FMath::IsNearlyEqual(Blade->GetRelativeLocation().Z, BladeZ, 0.01f));
	TestTrue(TEXT("Scallion gets shorter"), Board->ItemDisplay->GetRelativeScale3D().Y < FullScale.Y * 0.9f);
	TestFalse(TEXT("Board stops ticking when idle"), Board->IsActorTickEnabled());

	// 第 3 刀：馬上給蔥末，但蔥要等刀落下才消失，成品飛出來
	IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion);
	TestEqual(TEXT("Chop 3 -> chopped scallion"), Name(IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion)), Name(E::ChoppedScallion));
	TestTrue(TEXT("Scallion still there until the knife lands"), Board->ItemDisplay->IsVisible());
	FTestWorld::TickActor(Board, 1.5f, 90);
	TestFalse(TEXT("Scallion gone when done"), Board->ItemDisplay->IsVisible());
	TestFalse(TEXT("Pile gone when done"), Board->ResultPile->IsVisible());
	int32 Flyouts = 0;
	for (TActorIterator<AItemFlyout> It(W.World); It; ++It)
	{
		++Flyouts;
	}
	TestEqual(TEXT("Chopped scallion flies to the player"), Flyouts, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFlyoutTest, "Restaurant.Neil.Flyout", NEIL_TEST_FLAGS)
bool FNeilFlyoutTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	const FVector From(0.f, 0.f, 100.f);
	AItemFlyout* Flyout = AItemFlyout::Spawn(W.World, E::Egg, From, nullptr);
	if (!TestNotNull(TEXT("Flyout spawns"), Flyout)) return false;
	TWeakObjectPtr<AItemFlyout> Weak(Flyout);

	auto TickFor = [&](float Seconds)
	{
		const int32 Steps = FMath::Max(1, FMath::RoundToInt(Seconds * 120.f));
		for (int32 i = 0; i < Steps && Weak.IsValid(); ++i)
		{
			Weak->Tick(Seconds / Steps);
		}
	};

	TickFor(Flyout->PopDuration * 0.5f);
	TestTrue(TEXT("Pops up out of the station"), Flyout->GetActorLocation().Z > From.Z + 1.f);
	TickFor(Flyout->PopDuration * 0.5f + Flyout->HoldDuration + Flyout->FlyDuration * 0.5f);
	TestTrue(TEXT("Still full size mid-flight (reads as coming at you)"), Flyout->GetActorScale3D().X > 0.9f);
	TickFor(Flyout->FlyDuration * 0.6f);
	TestFalse(TEXT("Gone when it reaches the player"), Weak.IsValid() && !Weak->IsActorBeingDestroyed());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFlyoutSlotTest, "Restaurant.Neil.FlyoutSlot", NEIL_TEST_FLAGS)
bool FNeilFlyoutSlotTest::RunTest(const FString& Parameters)
{
	const TArray<E> Before = { E::Egg, E::None, E::None, E::Rice };

	// 冰箱：AddItem 放進第一個空格（第 1 格），手上選的是第 0 格（也是蛋）→ 飛到新放進去的那格
	TestEqual(TEXT("Fridge: the slot that just changed"),
		AItemFlyout::PickTargetSlot(Before, { E::Egg, E::Egg, E::None, E::Rice }, 0, E::Egg), 1);
	// 檯面：結果放進選取的格子
	TestEqual(TEXT("Station: result replaces the selected slot"),
		AItemFlyout::PickTargetSlot(Before, { E::Egg, E::None, E::None, E::ChoppedScallion }, 3, E::ChoppedScallion), 3);
	// 飛的時候物品欄還沒變（或生成時已經變了）→ 選取的格子有這個物品就飛那格
	TestEqual(TEXT("No change yet: selected slot holds it"),
		AItemFlyout::PickTargetSlot(Before, Before, 3, E::Rice), 3);
	TestEqual(TEXT("No change: first slot holding it"),
		AItemFlyout::PickTargetSlot(Before, Before, 1, E::Rice), 3);
	TestEqual(TEXT("Not in inventory: no slot"),
		AItemFlyout::PickTargetSlot(Before, Before, 0, E::Coffee), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilItemVisualsTest, "Restaurant.Neil.ItemVisuals", NEIL_TEST_FLAGS)
bool FNeilItemVisualsTest::RunTest(const FString& Parameters)
{
	TestNull(TEXT("None has no mesh"), UNeilItemVisuals::GetItemMesh(E::None));
	const UEnum* Enum = StaticEnum<E>();
	for (int32 i = 0; i < Enum->NumEnums() - 1; ++i)
	{
		const E Item = static_cast<E>(Enum->GetValueByIndex(i));
		if (Item == E::None)
		{
			continue;
		}
		TestNotNull(*FString::Printf(TEXT("%s has an art mesh"), *Name(Item)), UNeilItemVisuals::GetItemMesh(Item));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilAssemblyBlueprintTest, "Restaurant.Neil.Blueprint.Assembly", NEIL_TEST_FLAGS)
bool FNeilAssemblyBlueprintTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AAssemblyStation* Station = SpawnBlueprint<AAssemblyStation>(W, TEXT("/Game/Interaction/BP_AssemblyStation"));
	if (!TestNotNull(TEXT("BP_AssemblyStation loads"), Station)) return false;

	// 每種食材、每道菜都要有外觀（ItemLooks 的 key 有沒有對上）
	for (E Item : { E::Egg, E::Rice, E::Meat, E::Sauce, E::ChoppedScallion, E::WashedVegetable,
	                E::EggFriedRice, E::BeefBrisketRice, E::SauceStirFryMeat, E::Salad })
	{
		const FRestaurantItemLook* Look = Station->ItemLooks.Find(Item);
		TestTrue(FString::Printf(TEXT("Look for %s"), *Name(Item)), Look && Look->Mesh != nullptr);
	}

	TestFalse(TEXT("Nothing shown at start"), Station->IngredientDisplay0->IsVisible() || Station->DishDisplay->IsVisible());
	IRestaurantInteractable::Execute_Interact(Station, nullptr, E::Egg);
	TestTrue(TEXT("Egg shown in slot 0"), Station->IngredientDisplay0->IsVisible() && Station->IngredientDisplay0->GetStaticMesh() != nullptr);
	TestFalse(TEXT("Slot 1 still empty"), Station->IngredientDisplay1->IsVisible());
	IRestaurantInteractable::Execute_Interact(Station, nullptr, E::ChoppedScallion);
	IRestaurantInteractable::Execute_Interact(Station, nullptr, E::Rice);
	TestTrue(TEXT("Dish shown"), Station->DishDisplay->IsVisible());
	// rayyo 的菜只有食物（#6），要裝在碗裡，跟客人桌上看到的一樣
	TestTrue(TEXT("Dish sits in a bowl"), Station->DishBowl->IsVisible() && Station->DishBowl->GetStaticMesh() != nullptr);
	TestFalse(TEXT("Ingredients hidden after assembling"), Station->IngredientDisplay0->IsVisible());
	FTestWorld::TickActor(Station, 1.f);
	TestEqual(TEXT("Taken dish"), Name(IRestaurantInteractable::Execute_Interact(Station, nullptr, E::None)), Name(E::EggFriedRice));
	TestFalse(TEXT("Dish hidden after taking"), Station->DishDisplay->IsVisible());
	TestFalse(TEXT("Bowl hidden after taking"), Station->DishBowl->IsVisible());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilMopBlueprintTest, "Restaurant.Neil.Blueprint.CleaningToolStand", NEIL_TEST_FLAGS)
bool FNeilMopBlueprintTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	ACleaningToolStand* Stand = SpawnBlueprint<ACleaningToolStand>(W, TEXT("/Game/Interaction/BP_CleaningToolStand"));
	if (!TestNotNull(TEXT("BP_CleaningToolStand loads"), Stand)) return false;
	TestTrue(TEXT("Mop visible at start"), Visible(Stand, TEXT("MopHandle")));
	IRestaurantInteractable::Execute_Interact(Stand, nullptr, E::None);
	TestFalse(TEXT("Mop hidden when taken"), Visible(Stand, TEXT("MopHandle")) || Visible(Stand, TEXT("MopHead")));
	TestTrue(TEXT("Bucket stays"), Visible(Stand, TEXT("Bucket")));
	IRestaurantInteractable::Execute_Interact(Stand, nullptr, E::CleaningTool);
	TestTrue(TEXT("Mop back"), Visible(Stand, TEXT("MopHandle")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilStainBlueprintTest, "Restaurant.Neil.Blueprint.BloodStain", NEIL_TEST_FLAGS)
bool FNeilStainBlueprintTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	ABloodStain* Stain = SpawnBlueprint<ABloodStain>(W, TEXT("/Game/Interaction/BP_BloodStain"));
	if (!TestNotNull(TEXT("BP_BloodStain loads"), Stain)) return false;
	UStaticMeshComponent* Pool = Cast<UStaticMeshComponent>(FindComp(Stain, TEXT("Pool")));
	if (!TestNotNull(TEXT("Pool exists"), Pool)) return false;
	TestFalse(TEXT("Stain does not change the NavMesh"), Pool->CanEverAffectNavigation());
	TestTrue(TEXT("Stain blocks the pointer (Visibility)"), Pool->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);

	// rayyo 的特效：生成噴濺、延遲冒煙、清的時候閃光
	USceneComponent* Splat = FindComp(Stain, TEXT("FX_Splat"));
	USceneComponent* Poof = FindComp(Stain, TEXT("FX_PoofSmoke"));
	USceneComponent* Sparkle = FindComp(Stain, TEXT("FX_Sparkle"));
	if (!TestNotNull(TEXT("FX_Splat exists"), Splat) || !TestNotNull(TEXT("FX_PoofSmoke exists"), Poof) || !TestNotNull(TEXT("FX_Sparkle exists"), Sparkle)) return false;
	TestTrue(TEXT("Splat plays on spawn"), Splat->IsActive());
	TestFalse(TEXT("Poof waits"), Poof->IsActive());
	TestFalse(TEXT("Sparkle waits for cleaning"), Sparkle->IsActive());
	AddInfo(FString::Printf(TEXT("Stain scale %s, splat scale %s, abs %d"), *Stain->GetActorScale3D().ToString(), *Splat->GetComponentScale().ToString(), Splat->IsUsingAbsoluteScale()));
	TestTrue(TEXT("FX ignore the stain's random scale"), Splat->GetComponentScale().Equals(FVector::OneVector, 0.01));
	FTestWorld::TickActor(Stain, 1.9f, 19);
	TestTrue(TEXT("Poof plays after PoofDelay"), Poof->IsActive());

	IRestaurantInteractable::Execute_Interact(Stain, nullptr, E::CleaningTool);
	TestTrue(TEXT("Sparkle plays when cleaning starts"), Sparkle->IsActive());
	FTestWorld::TickActor(Stain, 0.7f, 7);
	TestTrue(TEXT("Stain itself is cleaned"), IsValid(Stain) && Stain->IsCleaned());
	TestFalse(TEXT("Cleaned stain is hidden"), Pool->IsVisible());
	TestTrue(TEXT("Actor waits for the sparkle"), IsValid(Stain));
	FTestWorld::TickActor(Stain, 0.8f, 8);
	TestFalse(TEXT("Cleaned stain is gone after the FX tail"), IsValid(Stain));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
