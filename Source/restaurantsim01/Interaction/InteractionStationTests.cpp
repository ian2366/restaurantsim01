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
#include "Interaction/FridgeDoorComponent.h"
#include "Interaction/GlowGazeButtonComponent.h"
#include "Core/RestaurantGazeTarget.h"
#include "Core/RestaurantInventoryComponent.h"
#include "GameFramework/Pawn.h"
#include "Interaction/NeilItemVisuals.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilAutoPickTest, "Restaurant.Neil.AutoPick", NEIL_TEST_FLAGS)
bool FNeilAutoPickTest::RunTest(const FString& Parameters)
{
	// 手上選的不是蔥：砧板自己到物品欄找蔥那一格來切；沒有蔥就提示「需要蔥」
	FTestWorld W;
	AFoodProcessorStation* Board = W.Spawn<AFoodProcessorStation>();
	Board->Kind = EFoodProcessKind::Chop;
	Board->ActionsRequired = 3;
	APawn* Pawn = W.World->SpawnActor<APawn>();
	URestaurantInventoryComponent* Inventory = NewObject<URestaurantInventoryComponent>(Pawn);
	Inventory->RegisterComponent();

	TestFalse(TEXT("No scallion anywhere: cannot chop"), IRestaurantInteractable::Execute_CanInteract(Board, Pawn, E::None));
	const FString Need = IRestaurantInteractable::Execute_GetInteractionText(Board, Pawn, E::None).ToString();
	TestTrue(TEXT("Hint says what is needed"), Need.StartsWith(TEXT("需要")) && Need.Contains(UEnum::GetDisplayValueAsText(E::Scallion).ToString()));

	Inventory->AddItem(E::Egg);      // 第 0 格（選中）
	Inventory->AddItem(E::Scallion); // 第 1 格
	Inventory->SetSelectedSlot(0);
	TestTrue(TEXT("Holding egg but scallion in inventory: can chop"), IRestaurantInteractable::Execute_CanInteract(Board, Pawn, E::Egg));
	TestEqual(TEXT("Chop 1 returns the egg unchanged"), Name(IRestaurantInteractable::Execute_Interact(Board, Pawn, E::Egg)), Name(E::Egg));
	TestEqual(TEXT("Scallion slot gets selected"), Inventory->GetSelectedSlot(), 1);
	TestEqual(TEXT("Chopping that scallion"), Name(Board->GetInProgressItem()), Name(E::Scallion));
	IRestaurantInteractable::Execute_Interact(Board, Pawn, E::Egg);
	IRestaurantInteractable::Execute_Interact(Board, Pawn, E::Egg);
	TestEqual(TEXT("Egg slot untouched"), Name(Inventory->GetItemAt(0)), Name(E::Egg));
	TestEqual(TEXT("Scallion slot became chopped scallion"), Name(Inventory->GetItemAt(1)), Name(E::ChoppedScallion));
	FTestWorld::TickActor(Board, 1.5f, 90);
	TestTrue(TEXT("Holding scallion still works directly"), IRestaurantInteractable::Execute_CanInteract(Board, nullptr, E::Scallion));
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
	// 合成動畫（2 秒）播完才能拿
	TestTrue(TEXT("Combine animation playing"), Station->IsCombining());
	TestFalse(TEXT("Cannot take while combining"), IRestaurantInteractable::Execute_CanInteract(Station, nullptr, E::None));
	TestEqual(TEXT("Interact while combining does nothing"), Name(IRestaurantInteractable::Execute_Interact(Station, nullptr, E::None)), Name(E::None));
	TestEqual(TEXT("Dish still there after blocked take"), Name(Station->GetReadyDish()), Name(E::EggFriedRice));
	FTestWorld::TickActor(Station, Station->CombineDuration + 0.1f, 40);
	TestFalse(TEXT("Combine finished"), Station->IsCombining());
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

	FTestWorld::TickActor(Station, Station->CombineDuration + 1.f, 60);
	TestFalse(TEXT("Assembly stops ticking after the animation"), Station->IsActorTickEnabled());
	TestEqual(TEXT("No sparks left"), Station->GetVisibleSparkCount(), 0);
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
	// 2026-12-10 neil：洗一下就好，但一次要洗久一點；水是一直流下來的水滴（不是圓柱）；洗的時候菜要看得到
	FTestWorld W;
	AFoodProcessorStation* Sink = SpawnBlueprint<AFoodProcessorStation>(W, TEXT("/Game/Interaction/BP_Sink"));
	if (!TestNotNull(TEXT("BP_Sink loads"), Sink)) return false;
	TestTrue(TEXT("Kind is Wash"), Sink->Kind == EFoodProcessKind::Wash);
	TestEqual(TEXT("One scrub washes the vegetable"), Sink->ActionsRequired, 1);
	TestTrue(TEXT("One wash takes a while (>= 2.5 s)"), Sink->ActionAnimDuration * Sink->ImpactTime >= 2.5f);
	TestFalse(TEXT("Nothing in sink at start"), Sink->ItemDisplay->IsVisible());
	TestEqual(TEXT("No water at start"), Sink->GetStreamDropCount(), 0);

	TestEqual(TEXT("Wash -> washed vegetable"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Vegetable)), Name(E::WashedVegetable));
	TestTrue(TEXT("Vegetable shows in sink while washing"), Sink->ItemDisplay->IsVisible());
	TestTrue(TEXT("Vegetable uses the art mesh"), Sink->ItemDisplay->GetStaticMesh() == UNeilItemVisuals::GetItemMesh(E::Vegetable));
	TestFalse(TEXT("Can't start another wash until this one is done"), IRestaurantInteractable::Execute_CanInteract(Sink, nullptr, E::Vegetable));
	// 菜要在水槽邊緣上方看得到（站在檯子前面也看得到）
	const float RimZ = Sink->GetActorLocation().Z;
	TestTrue(TEXT("Vegetable top pokes above the sink rim"), Sink->ItemDisplay->Bounds.Origin.Z + Sink->ItemDisplay->Bounds.BoxExtent.Z > RimZ);

	UMaterialInstanceDynamic* Overlay = Cast<UMaterialInstanceDynamic>(Sink->ItemDisplay->GetOverlayMaterial());
	if (!TestNotNull(TEXT("Vegetable has the dirt/wet overlay"), Overlay)) return false;
	auto Param = [Overlay](const TCHAR* P) { float V = -1.f; Overlay->GetScalarParameterValue(FName(P), V); return V; };
	TestTrue(TEXT("Unwashed vegetable looks dirty, dry, dull"), Param(TEXT("Dirt")) > 0.95f && Param(TEXT("Wet")) < 0.05f && Param(TEXT("Fresh")) < 0.05f);

	// 洗到一半：水一直在流、髒污掉一部分、菜已經濕了而且有水珠
	const float Wash = Sink->ActionAnimDuration * Sink->ImpactTime;
	FTestWorld::TickActor(Sink, Wash * 0.6f, 120);
	// 2026-12-10 neil：照卡通參考影片——連續的淡藍水柱打在菜上、水花往外甩、水槽底有淺水
	TestTrue(TEXT("Continuous water column runs mid-wash"), Visible(Sink, TEXT("WaterStream")));
	const float VegTop = Sink->ItemDisplay->Bounds.Origin.Z + Sink->ItemDisplay->Bounds.BoxExtent.Z;
	const FBoxSphereBounds Column = FindComp(Sink, TEXT("WaterStream"))->Bounds;
	TestTrue(TEXT("Water column ends on the vegetable"), FMath::Abs((Column.Origin.Z - Column.BoxExtent.Z) - VegTop) < 4.f);
	TestTrue(TEXT("Water splashes off the vegetable"), Sink->GetStreamDropCount() >= 4);
	TestTrue(TEXT("Water wraps the top of the vegetable"), Sink->WaterCrown->IsVisible());
	TestTrue(TEXT("Shallow water in the basin"), Sink->PoolSurface->IsVisible());
	TestTrue(TEXT("Vegetable only sways, no tumbling"), Sink->ItemWobble.GetManhattanDistance(FRotator::ZeroRotator) <= 15.f);
	const float RestZ = Sink->ItemDisplay->Bounds.Origin.Z;
	TestTrue(TEXT("Dirt is washing off gradually"), Param(TEXT("Dirt")) > 0.2f && Param(TEXT("Dirt")) < 0.8f);
	TestTrue(TEXT("Vegetable is wet mid-wash"), Param(TEXT("Wet")) > 0.9f);
	TestTrue(TEXT("Vegetable turns fresh and glossy as it is washed"), Param(TEXT("Fresh")) > 0.5f);
	TestTrue(TEXT("Station keeps its own overlay on the vegetable"), Sink->ItemDisplay->GetOverlayMaterial() == Overlay);
	TestTrue(TEXT("Still washing (vegetable not gone yet)"), Sink->ItemDisplay->IsVisible());
	// 最後被拿起來：飛走前先從水裡升起
	FTestWorld::TickActor(Sink, Wash * 0.37f, 60);
	TestTrue(TEXT("Vegetable lifts out of the water before flying off"), Sink->ItemDisplay->IsVisible() && Sink->ItemDisplay->Bounds.Origin.Z > RestZ + 5.f);

	// 洗完：菜飛走、水停
	FTestWorld::TickActor(Sink, Sink->ActionAnimDuration + Sink->DuringActionHold + 1.5f, 240);
	TestFalse(TEXT("Vegetable gone when done"), Sink->ItemDisplay->IsVisible());
	TestEqual(TEXT("Water stops after the wash"), Sink->GetStreamDropCount(), 0);
	TestFalse(TEXT("Water column off after the wash"), Visible(Sink, TEXT("WaterStream")));
	TestFalse(TEXT("Basin water gone after the wash"), Sink->PoolSurface->IsVisible() || Sink->WaterCrown->IsVisible());
	TestFalse(TEXT("Sink stops ticking"), Sink->IsActorTickEnabled());
	TestTrue(TEXT("Can wash the next one"), IRestaurantInteractable::Execute_CanInteract(Sink, nullptr, E::Vegetable));

	IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::DirtyBowl);
	TestFalse(TEXT("Bowl never shows in sink"), Sink->ItemDisplay->IsVisible());
	IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Vegetable);
	TestTrue(TEXT("Next vegetable starts dirty, dry, no droplets"), Param(TEXT("Dirt")) > 0.95f && Param(TEXT("Wet")) < 0.05f
		&& Sink->ItemDisplay->GetStaticMesh() == UNeilItemVisuals::GetItemMesh(E::Vegetable));
	FTestWorld::TickActor(Sink, Sink->ActionAnimDuration + Sink->DuringActionHold + 1.5f, 240);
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

// 冰箱自動開門（#61）：關著時看不到、拿不到裡面的食材；看門 → 門往外開、食材出現；不看了 → 關門、食材藏起來
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFridgeDoorTest, "Restaurant.Neil.Blueprint.FridgeDoor", NEIL_TEST_FLAGS)
bool FNeilFridgeDoorTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AActor* Fridge = SpawnBlueprint<AActor>(W, TEXT("/Game/Interaction/BP_Fridge"));
	if (!TestNotNull(TEXT("BP_Fridge loads"), Fridge)) return false;
	UFridgeDoorComponent* Door = Fridge->FindComponentByClass<UFridgeDoorComponent>();
	UGlowGazeButtonComponent* Egg = Cast<UGlowGazeButtonComponent>(FindComp(Fridge, TEXT("Glow_Egg")));
	USceneComponent* DoorL = FindComp(Fridge, TEXT("DoorTopL"));
	USceneComponent* DoorR = FindComp(Fridge, TEXT("DoorTopR"));
	if (!TestNotNull(TEXT("Fridge has Fridge Door"), Door) || !TestNotNull(TEXT("Egg button"), Egg)
		|| !TestNotNull(TEXT("DoorL"), DoorL) || !TestNotNull(TEXT("DoorR"), DoorR)) return false;
	TestEqual(TEXT("Both doors found"), Door->GetDoorCount(), 2);

	const auto Tick = [Door](float Seconds)
	{
		for (int32 i = 0; i < FMath::CeilToInt(Seconds / 0.02f); ++i)
		{
			Door->TickComponent(0.02f, LEVELTICK_All, nullptr);
		}
	};
	const FVector LClosed = DoorL->GetRelativeLocation();
	const FVector RClosed = DoorR->GetRelativeLocation();
	// 門的軸心就在鉸鍊旁邊，看門「內側邊」（把手那邊，離軸心 50 公分）有沒有往前甩出來
	const auto InnerEdge = [](USceneComponent* D) { return D->GetRelativeTransform().TransformPosition(FVector(0.f, 50.f, 0.f)); };
	const FVector LEdgeClosed = InnerEdge(DoorL);
	const FVector REdgeClosed = InnerEdge(DoorR);

	// 關著
	TestFalse(TEXT("Closed: food hidden"), Egg->IsVisible() || FindComp(Fridge, TEXT("Face_Egg"))->IsVisible());
	TestFalse(TEXT("Closed: food not gazeable"), Egg->IsCollisionEnabled());
	TestTrue(TEXT("Closed: door zone blocks gaze"), Door->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block && Door->IsCollisionEnabled());
	TestTrue(TEXT("Closed: can gaze the door"), IRestaurantGazeTarget::Execute_CanGaze(Door, nullptr));

	// 看滿 → 開門
	IRestaurantGazeTarget::Execute_OnGazeTriggered(Door, nullptr);
	TestTrue(TEXT("Open: is open"), Door->IsOpen());
	TestFalse(TEXT("Open: food waits until the doors are out of the way"), FindComp(Fridge, TEXT("Face_Egg"))->IsVisible());
	Tick(0.2f);
	TestTrue(TEXT("Open: food shows once doors swing past"), FindComp(Fridge, TEXT("Face_Egg"))->IsVisible());
	TestTrue(TEXT("Open: food pops in one by one"), Egg->IsRefilling());
	TestTrue(TEXT("Open: cold mist puffs out"), Door->GetMistCount() > 0);
	TestTrue(TEXT("Open: food gazeable"), Egg->IsCollisionEnabled());
	TestFalse(TEXT("Open: door zone no longer blocks the food"), Door->IsCollisionEnabled());
	TestFalse(TEXT("Open: cannot re-open"), IRestaurantGazeTarget::Execute_CanGaze(Door, nullptr));

	// 回彈：中途超過開門角度，最後停在開門角度
	float MaxAngle = 0.f;
	for (int32 i = 0; i < 20; ++i)
	{
		Tick(0.02f);
		MaxAngle = FMath::Max(MaxAngle, Door->GetCurrentDoorAngle());
	}
	TestTrue(TEXT("Open: door overshoots"), MaxAngle > Door->OpenAngle + 1.f);
	TestEqual(TEXT("Open: settles at open angle"), Door->GetCurrentDoorAngle(), Door->OpenAngle, 0.5f);
	// 門往外（+X）轉，轉軸在外側，所以兩扇門的中心都往前、往外移
	TestTrue(TEXT("Open: left door swings out front"), InnerEdge(DoorL).X > LEdgeClosed.X + 30.f);
	TestTrue(TEXT("Open: right door swings out front"), InnerEdge(DoorR).X > REdgeClosed.X + 30.f);
	TestTrue(TEXT("Open: left door clears the opening"), InnerEdge(DoorL).Y > LEdgeClosed.Y + 30.f);
	TestTrue(TEXT("Open: right door clears the opening"), InnerEdge(DoorR).Y < REdgeClosed.Y - 30.f);
	TestTrue(TEXT("Open: doors mirror each other"), FMath::IsNearlyEqual(InnerEdge(DoorL).Y, -InnerEdge(DoorR).Y, 0.5f));

	// 沒有玩家在看 → CloseDelay 秒後關門（開門那 0.6 秒已經算在沒人看的時間裡），關好才藏食材
	Tick(Door->CloseDelay - 0.6f + 0.03f);
	TestFalse(TEXT("Idle: closing"), Door->IsOpen());
	TestTrue(TEXT("Closing: food still visible while doors move"), FindComp(Fridge, TEXT("Face_Egg"))->IsVisible());
	Tick(Door->CloseDuration + 0.1f);
	TestEqual(TEXT("Closed again: door angle 0"), Door->GetCurrentDoorAngle(), 0.f, 0.01f);
	TestTrue(TEXT("Closed again: doors back in place"), DoorL->GetRelativeLocation().Equals(LClosed, 0.01f) && DoorR->GetRelativeLocation().Equals(RClosed, 0.01f));
	TestFalse(TEXT("Closed again: food hidden"), FindComp(Fridge, TEXT("Face_Egg"))->IsVisible());
	TestFalse(TEXT("Closed again: food not gazeable"), Egg->IsCollisionEnabled());
	TestTrue(TEXT("Closed again: door zone blocks gaze"), Door->IsCollisionEnabled());

	// 看著＋按扳機：關著的門 → 馬上開；看著裡面的食材 → 馬上拿
	APawn* Pawn = W.World->SpawnActor<APawn>();
	URestaurantInventoryComponent* Inventory = NewObject<URestaurantInventoryComponent>(Pawn);
	Inventory->RegisterComponent();
	TestFalse(TEXT("Trigger: food can't be taken through closed doors"), Door->TakeGazed(Pawn, Egg));
	TestTrue(TEXT("Trigger on door: opens"), Door->TakeGazed(Pawn, Door) && Door->IsOpen());
	Tick(0.3f);
	TestTrue(TEXT("Trigger on egg: takes it"), Door->TakeGazed(Pawn, Egg) && Inventory->HasItem(E::Egg));
	TestTrue(TEXT("Trigger on egg: egg is picked up"), Egg->IsGrabbing());
	{
		// 藍色光圈拿掉了：拿起來時不會有光圈，但食材會發光（凝視按鈕本身是 Hidden In Game，發光不能跟著它判斷成看不見）
		Egg->TickComponent(0.05f, LEVELTICK_All, nullptr);
		TArray<USceneComponent*> Kids;
		Egg->GetChildrenComponents(false, Kids);
		TestFalse(TEXT("No ring billboard"), Kids.ContainsByPredicate([](USceneComponent* K) { return K->IsA<UMaterialBillboardComponent>(); }));
		TestTrue(TEXT("Egg glows while lifted"), Egg->GetCurrentGlow() > 1.f);
		const FVector MeshLoc0 = FindComp(Fridge, TEXT("Face_Rice"))->GetRelativeLocation();
		UGlowGazeButtonComponent* Rice = Cast<UGlowGazeButtonComponent>(FindComp(Fridge, TEXT("Glow_Rice")));
		for (int32 i = 0; i < 30; ++i) { Rice->TickComponent(0.02f, LEVELTICK_All, nullptr); }
		TestFalse(TEXT("Food bobs while the fridge is open"), FindComp(Fridge, TEXT("Face_Rice"))->GetRelativeLocation().Equals(MeshLoc0, 0.01f));
	}
	TestFalse(TEXT("Trigger on other things: ignored"), Door->TakeGazed(Pawn, Pawn));
	Door->Close();
	Tick(Door->CloseDuration + 0.1f);

	// 雷射＋扳機也能開
	TestTrue(TEXT("Pointer: can interact"), IRestaurantInteractable::Execute_CanInteract(Door, nullptr, E::None));
	TestEqual(TEXT("Pointer: hand unchanged"), IRestaurantInteractable::Execute_Interact(Door, nullptr, E::Egg), E::Egg);
	TestTrue(TEXT("Pointer: opens"), Door->IsOpen());
	TestFalse(TEXT("Pointer: interior not through the closed doors"), FindComp(Fridge, TEXT("Face_Egg"))->IsVisible());
	return true;
}

// rayyo 的上層空心冰箱（#61 v2）：本體換 SM_Fridge_Open、下門做在本體裡（舊的下門元件拿掉）、
// 上門換 SM_Fridge_DoorTop 放在鉸鏈 Socket、食材擺在 Socket_Item_*，站在冰箱前看得到每一個食材
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFridgeV2Test, "Restaurant.Neil.Blueprint.FridgeV2", NEIL_TEST_FLAGS)
bool FNeilFridgeV2Test::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AActor* Fridge = SpawnBlueprint<AActor>(W, TEXT("/Game/Interaction/BP_Fridge"));
	if (!TestNotNull(TEXT("BP_Fridge loads"), Fridge)) return false;
	UStaticMeshComponent* Body = Cast<UStaticMeshComponent>(FindComp(Fridge, TEXT("FridgeBody")));
	if (!TestNotNull(TEXT("FridgeBody"), Body) || !TestNotNull(TEXT("FridgeBody mesh"), Body->GetStaticMesh().Get())) return false;
	TestEqual(TEXT("Body is the hollow fridge"), Body->GetStaticMesh()->GetName(), FString(TEXT("SM_Fridge_Open")));
	TestNull(TEXT("Old lower door L removed"), FindComp(Fridge, TEXT("DoorL")));
	TestNull(TEXT("Old lower door R removed"), FindComp(Fridge, TEXT("DoorR")));
	for (const TCHAR* Stand : { TEXT("Inside_Back"), TEXT("Inside_Floor"), TEXT("Inside_Shelf") })
	{
		TestNull(*FString::Printf(TEXT("Placeholder %s removed"), Stand), FindComp(Fridge, Stand));
	}

	const struct { const TCHAR* Door; const TCHAR* Socket; float ScaleY; } Doors[] = {
		{ TEXT("DoorTopL"), TEXT("Socket_DoorTopHinge_L"), -1.f }, { TEXT("DoorTopR"), TEXT("Socket_DoorTopHinge_R"), 1.f } };
	for (const auto& D : Doors)
	{
		UStaticMeshComponent* Door = Cast<UStaticMeshComponent>(FindComp(Fridge, D.Door));
		if (!TestNotNull(D.Door, Door) || !TestNotNull(TEXT("Door mesh"), Door->GetStaticMesh().Get())) continue;
		TestEqual(*FString::Printf(TEXT("%s mesh"), D.Door), Door->GetStaticMesh()->GetName(), FString(TEXT("SM_Fridge_DoorTop")));
		TestTrue(*FString::Printf(TEXT("%s on hinge socket"), D.Door), Door->GetComponentLocation().Equals(Body->GetSocketLocation(D.Socket), 0.5f));
		TestTrue(*FString::Printf(TEXT("%s not flipped"), D.Door), Door->GetRelativeRotation().IsNearlyZero(0.1f)
			&& Door->GetRelativeScale3D().Equals(FVector(1.f, D.ScaleY, 1.f), 0.001f));
		TestTrue(*FString::Printf(TEXT("%s tagged"), D.Door), Door->ComponentHasTag(TEXT("FridgeDoor")));
	}

	// 食材的凝視按鈕：水平位置在 Socket 上，底部（食材模型最低點）貼著層板
	const struct { const TCHAR* Key; const TCHAR* Socket; } Items[] = {
		{ TEXT("Egg"), TEXT("Socket_Item_Top1") }, { TEXT("Scallion"), TEXT("Socket_Item_Top2") }, { TEXT("Rice"), TEXT("Socket_Item_Top3") },
		{ TEXT("Meat"), TEXT("Socket_Item_Bottom1") }, { TEXT("Sauce"), TEXT("Socket_Item_Bottom2") }, { TEXT("Veg"), TEXT("Socket_Item_Bottom3") } };
	for (const auto& I : Items) // 關著門、還沒開始演之前量：每個食材都在自己的 Socket 上
	{
		USceneComponent* Button = FindComp(Fridge, *FString::Printf(TEXT("Glow_%s"), I.Key));
		UStaticMeshComponent* Food = Cast<UStaticMeshComponent>(FindComp(Fridge, *FString::Printf(TEXT("Face_%s"), I.Key)));
		if (!TestNotNull(I.Key, Button) || !TestNotNull(I.Key, Food)) continue;
		const FVector Socket = Body->GetSocketLocation(I.Socket);
		TestTrue(*FString::Printf(TEXT("%s above its socket"), I.Key), FVector::Dist2D(Button->GetComponentLocation(), Socket) < 1.f);
		const FBox FoodBox = Food->CalcBounds(Food->GetComponentTransform()).GetBox();
		TestTrue(*FString::Printf(TEXT("%s sits on the shelf (bottom %.1f, shelf %.1f)"), I.Key, FoodBox.Min.Z, Socket.Z), FMath::IsNearlyEqual(FoodBox.Min.Z, Socket.Z, 1.0));
	}
	const FVector Front = Fridge->GetActorTransform().TransformPosition(FVector(150.f, 0.f, 0.f)); // 冰箱正面 +X
	{
		// 先確定打線真的打得到本體（下半部是實心的），不然下面「沒被擋」的檢查是白測
		FHitResult Hit;
		FCollisionQueryParams Params(TEXT("FridgeV2Solid"), true);
		Params.AddIgnoredComponent(Fridge->FindComponentByClass<UFridgeDoorComponent>());
		const bool bHit = W.World->LineTraceSingleByChannel(Hit, FVector(Front.X, Front.Y, 50.f), FVector(0.f, 0.f, 50.f), ECC_Visibility, Params);
		TestTrue(TEXT("Trace hits the solid lower body"), bHit && Hit.GetComponent() == Body);
	}
	// 開門、等門轉到底，再看食材
	UFridgeDoorComponent* DoorZone = Fridge->FindComponentByClass<UFridgeDoorComponent>();
	if (!TestNotNull(TEXT("Fridge Door"), DoorZone)) return false;
	IRestaurantGazeTarget::Execute_OnGazeTriggered(DoorZone, nullptr);
	TArray<UGlowGazeButtonComponent*> Buttons;
	Fridge->GetComponents(Buttons);
	for (int32 i = 0; i < 100; ++i) // 門轉到底、食材一個一個彈出來演完（這段時間沒有人看，但還不到 CloseDelay）
	{
		DoorZone->TickComponent(0.02f, LEVELTICK_All, nullptr);
		for (UGlowGazeButtonComponent* Button : Buttons) { Button->TickComponent(0.02f, LEVELTICK_All, nullptr); }
	}
	TestTrue(TEXT("Still open while tracing"), DoorZone->IsOpen());
	for (const auto& I : Items)
	{
		USceneComponent* Button = FindComp(Fridge, *FString::Printf(TEXT("Glow_%s"), I.Key));
		UStaticMeshComponent* Food = Cast<UStaticMeshComponent>(FindComp(Fridge, *FString::Printf(TEXT("Face_%s"), I.Key)));
		if (!TestNotNull(I.Key, Button) || !TestNotNull(I.Key, Food)) continue;
		const FBox FoodBox = Food->CalcBounds(Food->GetComponentTransform()).GetBox();

		// 站在冰箱前 150 cm、眼睛 160 cm 往食材中心看：本體和門都不能擋住
		const FVector Eye(Front.X, Front.Y, 160.f);
		TArray<FHitResult> Hits;
		FCollisionQueryParams Params(TEXT("FridgeV2"), true);
		Params.AddIgnoredComponent(Fridge->FindComponentByClass<UFridgeDoorComponent>()); // 開門後這塊不擋（FridgeDoor 測試有驗）
		W.World->LineTraceMultiByChannel(Hits, Eye, FoodBox.GetCenter(), ECC_Visibility, Params);
		const FHitResult* Blocker = Hits.FindByPredicate([Body](const FHitResult& H)
			{ return H.GetComponent() == Body || H.GetComponent()->ComponentHasTag(TEXT("FridgeDoor")); });
		TestNull(*FString::Printf(TEXT("%s visible from the front (blocked by %s)"), I.Key,
			Blocker ? *Blocker->GetComponent()->GetName() : TEXT("-")), Blocker);
	}
	return true;
}

// 冰箱裡的食材：拿起來（往上、往玩家浮、變大）→ 光圈爆開、星星、飛進物品欄 → 架上先空著、再「補貨」彈回來
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFridgeRefillTest, "Restaurant.Neil.Blueprint.FridgeRefill", NEIL_TEST_FLAGS)
bool FNeilFridgeRefillTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AActor* Fridge = SpawnBlueprint<AActor>(W, TEXT("/Game/Interaction/BP_Fridge"));
	if (!TestNotNull(TEXT("BP_Fridge loads"), Fridge)) return false;
	UGlowGazeButtonComponent* Egg = Cast<UGlowGazeButtonComponent>(FindComp(Fridge, TEXT("Glow_Egg")));
	UStaticMeshComponent* EggMesh = Cast<UStaticMeshComponent>(FindComp(Fridge, TEXT("Face_Egg")));
	if (!TestNotNull(TEXT("Egg button"), Egg) || !TestNotNull(TEXT("Egg mesh"), EggMesh)) return false;
	TestTrue(TEXT("Egg button refills"), Egg->bRefillOnTake);
	TestTrue(TEXT("Egg button's item mesh is the egg"), Egg->GetItemMesh() == EggMesh);
	TestTrue(TEXT("Egg shows the egg model"), EggMesh->GetStaticMesh() == UNeilItemVisuals::GetItemMesh(E::Egg));
	TestNull(TEXT("No blue progress ring (neil 12/16: removed)"), Egg->ProgressRingMaterial.Get());
	TestNotNull(TEXT("Has sparkles"), Egg->SparkleMaterial.Get());
	TestNotNull(TEXT("Has highlight overlay"), Egg->HighlightOverlay.Get());
	TestTrue(TEXT("Egg wears the highlight overlay"), EggMesh->GetOverlayMaterial() != nullptr);

	const auto Step = [Egg](float Seconds)
	{
		for (int32 i = 0; i < FMath::CeilToInt(Seconds / 0.02f) && Egg->IsComponentTickEnabled(); ++i)
		{
			Egg->TickComponent(0.02f, LEVELTICK_All, nullptr);
		}
	};

	APawn* Pawn = W.World->SpawnActor<APawn>();
	URestaurantInventoryComponent* Inventory = NewObject<URestaurantInventoryComponent>(Pawn);
	Inventory->RegisterComponent();
	const FVector BaseScale = Egg->GetRelativeScale3D();
	const FVector MeshScale = EggMesh->GetRelativeScale3D();
	const float StartZ = EggMesh->GetComponentLocation().Z;

	IRestaurantGazeTarget::Execute_OnGazeTriggered(Egg, Pawn);
	TestTrue(TEXT("Egg added"), Inventory->HasItem(E::Egg));
	TestTrue(TEXT("Picking up"), Egg->IsGrabbing());
	TestEqual(TEXT("Nothing flies yet"), CountFlyouts(W.World), 0);
	Step(Egg->GrabLiftDuration * 0.7f);
	TestTrue(TEXT("Egg floats up"), EggMesh->GetComponentLocation().Z > StartZ + Egg->GrabLiftHeight * 0.5f);
	TestTrue(TEXT("Egg grows while lifted"), EggMesh->GetRelativeScale3D().Z > MeshScale.Z * 1.15f);
	Step(Egg->GrabLiftDuration * 0.5f);
	TestFalse(TEXT("Lift done"), Egg->IsGrabbing());
	TestEqual(TEXT("Egg flies to the player"), CountFlyouts(W.World), 1);
	TestTrue(TEXT("Shelf egg is gone"), EggMesh->GetRelativeScale3D().Z < MeshScale.Z * 0.05f);
	TestTrue(TEXT("Button (gaze box) keeps its size"), Egg->GetRelativeScale3D().Z > BaseScale.Z * 0.9f);

	float MaxScale = 0.f;
	for (int32 i = 0; i < 80 && Egg->IsRefilling(); ++i)
	{
		Egg->TickComponent(0.02f, LEVELTICK_All, nullptr);
		MaxScale = FMath::Max(MaxScale, EggMesh->GetRelativeScale3D().Z / MeshScale.Z);
	}
	TestTrue(TEXT("New egg pops in (overshoot)"), MaxScale > 1.02f);
	TestFalse(TEXT("Refill done"), Egg->IsRefilling());
	Step(0.5f);
	TestTrue(TEXT("Egg back to normal size"), Egg->GetRelativeScale3D().Equals(BaseScale, 0.001f));
	TestTrue(TEXT("Egg mesh back on the shelf"), FMath::IsNearlyEqual(EggMesh->GetComponentLocation().Z, StartZ, Egg->IdleBob + 0.1f));
	TestTrue(TEXT("Egg mesh back to normal size"), EggMesh->GetRelativeScale3D().Equals(MeshScale, 0.001f));
	return true;
}

// 物品欄滿了：凝視冰箱按鍵不能演「拿到了」（不出蛋、不飛），要改成按鍵左右抖一下；空出一格再看就正常拿到
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilGazeFullInventoryTest, "Restaurant.Neil.Blueprint.GazeFullInventory", NEIL_TEST_FLAGS)
bool FNeilGazeFullInventoryTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AActor* Fridge = SpawnBlueprint<AActor>(W, TEXT("/Game/Interaction/BP_Fridge"));
	if (!TestNotNull(TEXT("BP_Fridge loads"), Fridge)) return false;
	UDispenseFeedbackComponent* Dispenser = Fridge->FindComponentByClass<UDispenseFeedbackComponent>();
	UGlowGazeButtonComponent* EggButton = Cast<UGlowGazeButtonComponent>(FindComp(Fridge, TEXT("Glow_Egg")));
	if (!TestNotNull(TEXT("Fridge has Dispense Feedback"), Dispenser) || !TestNotNull(TEXT("Egg button is a Glow Gaze Button"), EggButton)) return false;

	// 測試用玩家：只有物品欄，塞滿飯
	APawn* Pawn = W.World->SpawnActor<APawn>();
	URestaurantInventoryComponent* Inventory = NewObject<URestaurantInventoryComponent>(Pawn);
	Inventory->RegisterComponent();
	int32 Guard = 0;
	while (Inventory->AddItem(E::Rice) && ++Guard < 32) {}
	if (!TestTrue(TEXT("Inventory is full"), Inventory->IsFull())) return false;
	const TArray<E> FullSlots = Inventory->GetSlots();
	const FVector ButtonLoc = EggButton->GetRelativeLocation();

	IRestaurantGazeTarget::Execute_OnGazeTriggered(EggButton, Pawn);
	TestEqual(TEXT("Full: inventory unchanged"), Inventory->GetSlots(), FullSlots);
	TestFalse(TEXT("Full: fridge does not dispense"), Dispenser->IsBusy());
	TestEqual(TEXT("Full: no egg flies"), CountFlyouts(W.World), 0);
	TestTrue(TEXT("Full: button says no"), EggButton->IsDenying());
	float MaxOffset = 0.f;
	for (int32 i = 0; i < 30 && EggButton->IsComponentTickEnabled(); ++i)
	{
		EggButton->TickComponent(0.02f, LEVELTICK_All, nullptr);
		MaxOffset = FMath::Max(MaxOffset, (EggButton->GetRelativeLocation() - ButtonLoc).Size());
	}
	TestTrue(TEXT("Full: button shakes"), MaxOffset > 0.3f);
	TestFalse(TEXT("Full: shake ends"), EggButton->IsDenying());
	TestTrue(TEXT("Full: button back in place"), EggButton->GetRelativeLocation().Equals(ButtonLoc, 0.001f));

	// 空出一格：正常拿到蛋，也正常演出
	Inventory->SetItemAt(0, E::None);
	IRestaurantGazeTarget::Execute_OnGazeTriggered(EggButton, Pawn);
	TestTrue(TEXT("Free slot: egg added"), Inventory->HasItem(E::Egg));
	TestTrue(TEXT("Free slot: egg is picked up"), EggButton->IsGrabbing());
	TestFalse(TEXT("Free slot: no shake"), EggButton->IsDenying());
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

	// 第 1 下：蔥出現（rayyo 的模型），刀連剁好幾刀、一路往前推，切下的蔥花片留在砧板上
	const int32 N = Board->ChopsPerAction;
	TestTrue(TEXT("Board chops in bursts (like the reference video)"), N > 1);
	TestTrue(TEXT("Board cuts ring slices"), Board->SlicesPerChop > 0);
	const FVector BladeStart = Blade->GetRelativeLocation();
	IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion);
	TestTrue(TEXT("Scallion on board while chopping"), Board->ItemDisplay->IsVisible());
	TestTrue(TEXT("Scallion uses the art mesh"), Board->ItemDisplay->GetStaticMesh() == UNeilItemVisuals::GetItemMesh(E::Scallion));
	const FVector FullScale = Board->ItemDisplay->GetRelativeScale3D();
	FTestWorld::TickActor(Board, Board->ActionAnimDuration * (Board->ImpactTime + 0.03f) / N, 4);
	TestTrue(TEXT("Knife goes down on the first chop"), Blade->GetRelativeLocation().Z < BladeZ - 3.f);
	TestEqual(TEXT("First chop counted"), Board->GetShownChops(), 1);
	TestTrue(TEXT("A ring slice is cut on the first chop"), Board->GetSliceCount() >= 1);
	TestTrue(TEXT("Impact lines on each chop"), Board->ImpactLineCount > 0 && Board->ImpactLineMaterial != nullptr);
	FTestWorld::TickActor(Board, Board->ActionAnimDuration * 0.5f, 30);
	TestTrue(TEXT("Several chops by mid-press"), Board->GetShownChops() >= N / 2);
	FTestWorld::TickActor(Board, 1.5f, 90);
	TestEqual(TEXT("All chops of the press done"), Board->GetShownChops(), N);
	TestEqual(TEXT("One slice pile per chop stays on the board"), Board->GetSliceCount(), N * Board->SlicesPerChop);
	TestFalse(TEXT("Old pile mesh hidden (slices are the pile)"), Board->ResultPile->IsVisible());
	TestTrue(TEXT("Knife back up after chop"), FMath::IsNearlyEqual(Blade->GetRelativeLocation().Z, BladeZ, 0.05f));
	TestTrue(TEXT("Knife moved along the scallion"), FVector::Dist2D(Blade->GetRelativeLocation(), BladeStart) > 1.f);
	TestTrue(TEXT("Scallion gets shorter"), Board->ItemDisplay->GetRelativeScale3D().GetMin() < FullScale.GetMin() * 0.95f);
	TestFalse(TEXT("Board stops ticking when idle"), Board->IsActorTickEnabled());

	// 第 3 刀：馬上給蔥末，但蔥要等刀落下才消失，成品飛出來
	IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion);
	TestEqual(TEXT("Chop 3 -> chopped scallion"), Name(IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion)), Name(E::ChoppedScallion));
	TestTrue(TEXT("Scallion still there until the knife lands"), Board->ItemDisplay->IsVisible());
	FTestWorld::TickActor(Board, 1.5f, 90);
	TestFalse(TEXT("Scallion gone when done"), Board->ItemDisplay->IsVisible());
	TestFalse(TEXT("Pile gone when done"), Board->ResultPile->IsVisible());
	TestEqual(TEXT("Slices cleared when done"), Board->GetSliceCount(), 0);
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
	TestNull(TEXT("Egg flyout has no overlay"), Flyout->Mesh->GetOverlayMaterial());
	if (AItemFlyout* Washed = AItemFlyout::Spawn(W.World, E::WashedVegetable, From, nullptr))
	{
		TestNotNull(TEXT("Washed vegetable flies out fresh and glossy"), Washed->Mesh->GetOverlayMaterial());
		Washed->Destroy();
	}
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

	// 2026-12-11：rayyo 重做了洗過的菜（水珠改成扁平反光，#43）→ 用回它自己的模型，再疊一層鮮豔光澤
	TestTrue(TEXT("Washed vegetable uses rayyo's remade washed mesh"),
		UNeilItemVisuals::GetItemMesh(E::WashedVegetable) != UNeilItemVisuals::GetItemMesh(E::Vegetable));
	UMaterialInstanceDynamic* Fresh = Cast<UMaterialInstanceDynamic>(UNeilItemVisuals::CreateItemOverlay(E::WashedVegetable, GetTransientPackage()));
	if (TestNotNull(TEXT("Washed vegetable has a fresh/glossy overlay"), Fresh))
	{
		float V = 0.f;
		Fresh->GetScalarParameterValue(FName(TEXT("Fresh")), V);
		TestTrue(TEXT("Overlay is fully fresh"), V > 0.95f);
	}
	TestNull(TEXT("Raw vegetable has no overlay"), UNeilItemVisuals::CreateItemOverlay(E::Vegetable, GetTransientPackage()));
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(GetTransientPackage());
	UNeilItemVisuals::ApplyItemMesh(Comp, E::WashedVegetable, 20.f);
	TestNotNull(TEXT("ApplyItemMesh puts the fresh overlay on washed vegetable"), Comp->GetOverlayMaterial());
	UNeilItemVisuals::ApplyItemMesh(Comp, E::Egg, 20.f);
	TestNull(TEXT("ApplyItemMesh clears the overlay for other items"), Comp->GetOverlayMaterial());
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
	const FVector Slot0Start = Station->IngredientDisplay0->GetComponentLocation();
	IRestaurantInteractable::Execute_Interact(Station, nullptr, E::Rice);

	// 合成動畫：食材飄起來繞圈 → 金光爆開 → 碗和菜彈出來
	TestNotNull(TEXT("Glow material set (M_Neil_GoldGlow)"), Station->GlowMaterial.Get());
	TestTrue(TEXT("Combining right after the last ingredient"), Station->IsCombining());
	TestFalse(TEXT("Dish hidden until the flash"), Station->DishDisplay->IsVisible());
	TestTrue(TEXT("Ingredients still shown at the start"), Station->IngredientDisplay0->IsVisible() && Station->IngredientDisplay2->IsVisible());
	TestEqual(TEXT("Ready dish already decided"), Name(Station->GetReadyDish()), Name(E::EggFriedRice));

	const float D = Station->CombineDuration;
	FTestWorld::TickActor(Station, D * 0.4f, 32);
	const FVector Center = Station->DishDisplay->GetComponentLocation() + FVector(0, 0, Station->CombineOrbitHeight);
	const FVector Slot0Mid = Station->IngredientDisplay0->GetComponentLocation();
	TestTrue(TEXT("Ingredient lifted while orbiting"), Slot0Mid.Z > Slot0Start.Z + 5.f);
	TestTrue(TEXT("Ingredient orbits near the center"), FVector::Dist2D(Slot0Mid, Center) < Station->CombineOrbitRadius + 2.f);
	TestTrue(TEXT("Golden trail sparks"), Station->GetVisibleSparkCount() >= 6);
	TestFalse(TEXT("No flash yet"), Station->Flash->IsVisible());

	FTestWorld::TickActor(Station, D * 0.35f, 28); // 0.75 D
	TestTrue(TEXT("Flash at the merge"), Station->Flash->IsVisible());
	TestEqual(TEXT("Rays burst out"), Station->GetVisibleRayCount(), 8);

	FTestWorld::TickActor(Station, D * 0.3f, 24); // 1.05 D
	TestFalse(TEXT("Combine done"), Station->IsCombining());
	TestTrue(TEXT("Dish shown"), Station->DishDisplay->IsVisible());
	TestTrue(TEXT("Dish back to normal size"), Station->DishDisplay->GetRelativeScale3D().Equals(Station->ItemLooks[E::EggFriedRice].Scale, 0.001f));
	// rayyo 的菜只有食物（#6），要裝在碗裡，跟客人桌上看到的一樣
	TestTrue(TEXT("Dish sits in a bowl"), Station->DishBowl->IsVisible() && Station->DishBowl->GetStaticMesh() != nullptr);
	TestFalse(TEXT("Ingredients hidden after assembling"), Station->IngredientDisplay0->IsVisible());
	TestFalse(TEXT("Flash gone"), Station->Flash->IsVisible() || Station->GetVisibleRayCount() > 0);
	FTestWorld::TickActor(Station, 1.f);
	TestEqual(TEXT("Sparks faded"), Station->GetVisibleSparkCount(), 0);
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
	// 2026-12-10 改成番茄醬：不播 NS_BloodSplat（會噴一圈小紅點），一灘用 neil 的 M_Neil_Ketchup
	TestFalse(TEXT("No red-dot splat particles"), Splat->IsActive());
	UMaterialInterface* PoolMat = Pool->GetMaterial(0);
	TestTrue(TEXT("Pool uses the ketchup material"), PoolMat && PoolMat->GetMaterial() && PoolMat->GetMaterial()->GetName() == TEXT("M_Neil_Ketchup"));
	for (UMaterialInterface* M : Stain->StainMaterials)
	{
		TestTrue(TEXT("Every stain shape is ketchup"), M && M->GetMaterial() && M->GetMaterial()->GetName() == TEXT("M_Neil_Ketchup"));
	}

	// 「啪」一下噴出來：剛生成很小，0.3 秒後回到原本大小
	const FVector PoolBase(1.5f, 1.5f, 1.f);
	TestTrue(TEXT("Ketchup starts small"), Pool->GetRelativeScale3D().X < PoolBase.X * 0.3f);
	TestTrue(TEXT("Splatting"), Stain->IsSplatting());

	// 番茄醬從身上噴出來：一坨一坨在空中，落地後併進那一灘（地上不留小點點）
	TArray<UStaticMeshComponent*> Blobs;
	for (int32 i = 0; i < 8; ++i)
	{
		if (UStaticMeshComponent* B = Cast<UStaticMeshComponent>(FindComp(Stain, *FString::Printf(TEXT("SquirtBlob%d"), i))))
		{
			Blobs.Add(B);
		}
	}
	TestEqual(TEXT("8 squirt blobs prepared"), Blobs.Num(), 8);
	TestTrue(TEXT("Blobs have no collision"), Blobs.Num() > 0 && Blobs[0]->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
	FTestWorld::TickActor(Stain, 0.1f, 2);
	int32 InAir = 0;
	for (UStaticMeshComponent* B : Blobs)
	{
		InAir += (B->IsVisible() && B->GetRelativeLocation().Z > 20.f) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Blobs in the air at 0.1 s: %d"), InAir));
	TestTrue(TEXT("Ketchup squirts through the air"), InAir >= 2);
	TestTrue(TEXT("Puddle waits for the first blob to land"), Pool->GetRelativeScale3D().X < PoolBase.X * 0.1f);
	FTestWorld::TickActor(Stain, 0.6f, 12);
	TestFalse(TEXT("Splat finished"), Stain->IsSplatting());
	AddInfo(FString::Printf(TEXT("Pool scale %s"), *Pool->GetRelativeScale3D().ToString()));
	TestTrue(TEXT("Ketchup back to full size"), Pool->GetRelativeScale3D().Equals(PoolBase, 0.01f));
	int32 Left = 0;
	for (UStaticMeshComponent* B : Blobs)
	{
		Left += B->IsVisible() ? 1 : 0;
	}
	TestEqual(TEXT("No blobs left lying around (no dots)"), Left, 0);
	TestFalse(TEXT("Poof waits"), Poof->IsActive());
	TestFalse(TEXT("Sparkle waits for cleaning"), Sparkle->IsActive());
	AddInfo(FString::Printf(TEXT("Stain scale %s, poof scale %s, abs %d"), *Stain->GetActorScale3D().ToString(), *Poof->GetComponentScale().ToString(), Poof->IsUsingAbsoluteScale()));
	TestTrue(TEXT("FX ignore the stain's random scale"), Poof->GetComponentScale().Equals(FVector::OneVector, 0.01));
	FTestWorld::TickActor(Stain, 1.3f, 13);
	TestTrue(TEXT("Poof plays after PoofDelay"), Poof->IsActive());

	IRestaurantInteractable::Execute_Interact(Stain, nullptr, E::CleaningTool);
	TestTrue(TEXT("Sparkle plays when cleaning starts"), Sparkle->IsActive());

	// 拖地動畫（參考影片 Hands_sweeping_kitchen_floor）：拖把左右來回拖 5 排，拖過的地方濕亮、冒泡泡、閃星星
	TestTrue(TEXT("Mop mesh set (SM_Mop)"), Stain->Mop && Stain->Mop->GetStaticMesh() != nullptr);
	TestTrue(TEXT("Wet / sparkle / bubble materials set"), Stain->WetMaterial && Stain->SparkleMaterial && Stain->BubbleMaterial);
	TestTrue(TEXT("Mopping"), Stain->IsMopping());
	const float StrokeEnd = Stain->MopInTime + Stain->MopStrokeTime;
	FTestWorld::TickActor(Stain, Stain->MopInTime + Stain->MopStrokeTime * 0.5f, 20);
	const FVector Head1 = Stain->Mop->GetComponentLocation();
	TestTrue(TEXT("Mop visible while mopping"), Stain->Mop->IsVisible());
	TestTrue(TEXT("Mop head on the floor"), FMath::Abs(Head1.Z - Stain->GetActorLocation().Z) < 3.f);
	TestTrue(TEXT("Mop handle leans (not upright)"), Stain->Mop->GetUpVector().Z < 0.9f && Stain->Mop->GetUpVector().Z > 0.2f);
	TestTrue(TEXT("Halfway through the strokes"), FMath::IsNearlyEqual(Stain->GetMopProgress(), 0.5f, 0.05f));
	TestTrue(TEXT("Wet floor shows where mopped"), Stain->WetSheen->IsVisible());
	TestTrue(TEXT("Ketchup still there halfway"), Pool->IsVisible() && !Stain->IsCleaned());
	TestTrue(TEXT("Bubbles from the mop"), Stain->GetVisibleBubbleCount() >= 3);
	TestTrue(TEXT("Sparkles on the clean part"), Stain->GetVisibleSparkleCount() >= 1);
	FTestWorld::TickActor(Stain, 0.15f, 3);
	TestTrue(TEXT("Mop moves side to side"), FVector::Dist(Stain->Mop->GetComponentLocation(), Head1) > 3.f);

	FTestWorld::TickActor(Stain, StrokeEnd - (Stain->MopInTime + Stain->MopStrokeTime * 0.5f) - 0.15f + 0.05f, 10);
	TestTrue(TEXT("Stain itself is cleaned"), IsValid(Stain) && Stain->IsCleaned());
	TestFalse(TEXT("Cleaned stain is hidden"), Pool->IsVisible());
	TestTrue(TEXT("Wet floor still shining"), Stain->WetSheen->IsVisible());
	TestTrue(TEXT("Actor waits for the mop / wet floor / sparkle"), IsValid(Stain));
	FTestWorld::TickActor(Stain, Stain->MopOutTime + 0.05f, 6);
	TestFalse(TEXT("Mop put away"), Stain->Mop->IsVisible());
	FTestWorld::TickActor(Stain, Stain->WetHoldTime + Stain->WetFadeTime + 0.8f, 30);
	TestFalse(TEXT("Cleaned stain is gone after the FX tail"), IsValid(Stain));
	return true;
}

namespace NeilTests
{
	/** 測試世界裡放一個方塊（地板、凳子），回傳頂面高度 */
	float SpawnBox(FTestWorld& W, const FVector& Center, const FVector& Scale)
	{
		AStaticMeshActor* Box = W.World->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);
		Box->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Box->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Box->SetActorScale3D(Scale);
		return Center.Z + 50.f * Scale.Z;
	}
}

// 2026-12-10 neil 的影片：客人坐著被打倒，血漬生在半空（座位高度），浮空的血漬又卡住玩家的身體，走不動。
// 同一天晚上改成：坐著被打倒 → 地板一大灘＋凳面一小灘（縮到放得下、不噴周圍小醬滴）；站著 → 只有地板。都不能擋人。
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilStainFloorTest, "Restaurant.Neil.Blueprint.BloodStainFloor", NEIL_TEST_FLAGS)
bool FNeilStainFloorTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	const float FloorTop = SpawnBox(W, FVector(0.f, 0.f, -10.f), FVector(10.f, 10.f, 0.2f));      // 地板頂面 0
	const float StoolTop = SpawnBox(W, FVector(0.f, 0.f, 33.f), FVector(0.4f, 0.4f, 0.66f));      // 凳子頂面 66

	UClass* Class = LoadClass<ABloodStain>(nullptr, TEXT("/Game/Interaction/BP_BloodStain.BP_BloodStain_C"));
	if (!TestNotNull(TEXT("BP_BloodStain loads"), Class)) return false;
	// 坐著被打倒時 ian 給的生成點其實在地板附近（2026-12-10 log：Z 2），XY 在凳子正上方。
	// 之前從 +30 往下找，起點在實心凳子裡 → 番茄醬被放進凳子內部、看不到（neil 影片 18-54-19）。
	const FVector SpawnAt(5.f, 5.f, 2.f);
	ABloodStain* Stain = W.World->SpawnActor<ABloodStain>(Class, SpawnAt, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Stain spawned"), Stain)) return false;

	AddInfo(FString::Printf(TEXT("Floor %.0f, stool %.0f, stain Z %.1f, scale %.2f"), FloorTop, StoolTop, Stain->GetActorLocation().Z, Stain->GetActorScale3D().X));
	// 2026-12-10 晚 neil：「正常人流血應該噴的到處都是」→ 坐著也一定有地板那一大灘，凳面上再一小灘
	TestTrue(TEXT("Seated: floor ketchup still on the floor"), Stain->IsOnSeat() && FMath::Abs(Stain->GetActorLocation().Z - FloorTop) < 2.f);
	TestTrue(TEXT("Stain keeps its X/Y"), FVector2D(Stain->GetActorLocation()).Equals(FVector2D(SpawnAt), 0.01f));
	UStaticMeshComponent* SeatPool = Stain->SeatPool;
	if (!TestNotNull(TEXT("SeatPool exists"), SeatPool)) return false;
	AddInfo(FString::Printf(TEXT("Seat pool Z %.1f, scale %s"), SeatPool->GetComponentLocation().Z, *SeatPool->GetComponentScale().ToString()));
	TestTrue(TEXT("Seated: a second puddle on the seat"), SeatPool->IsVisible() && FMath::Abs(SeatPool->GetComponentLocation().Z - StoolTop) < 2.f);
	// 凳子半徑 20 cm → 凳面那灘（含尖角，平面 150 cm 時約 StainRadius）要縮到差不多放得下
	TestTrue(TEXT("Seat puddle shrunk to fit the seat"), SeatPool->GetComponentScale().X / 1.5f * Stain->StainRadius < 20.f * 1.1f * Stain->RandomScaleRange.Y + 0.5f);
	UMaterialInstanceDynamic* SeatMID = Cast<UMaterialInstanceDynamic>(SeatPool->GetMaterial(0));
	float Spatter = -1.f;
	TestTrue(TEXT("Seat puddle has no spatter drops floating beside the seat"), SeatMID && SeatMID->GetScalarParameterValue(FName(TEXT("Spatter")), Spatter) && Spatter == 0.f);
	UStaticMeshComponent* FloorPool = Cast<UStaticMeshComponent>(FindComp(Stain, TEXT("Pool")));
	UMaterialInstanceDynamic* FloorMID = FloorPool ? Cast<UMaterialInstanceDynamic>(FloorPool->GetMaterial(0)) : nullptr;
	TestTrue(TEXT("Floor puddle sprays everywhere (spatter on)"), FloorMID && FloorMID->GetScalarParameterValue(FName(TEXT("Spatter")), Spatter) && Spatter == 1.f);

	// 站著被打倒（凳子旁邊）：貼地板、原本大小、有周圍小醬滴
	ABloodStain* Standing = W.World->SpawnActor<ABloodStain>(Class, FVector(120.f, 0.f, 0.f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Standing stain spawned"), Standing)) return false;
	TestTrue(TEXT("Standing: ketchup on the floor"), !Standing->IsOnSeat() && FMath::Abs(Standing->GetActorLocation().Z - FloorTop) < 2.f);
	TestTrue(TEXT("Standing: full size"), Standing->GetActorScale3D().X >= Standing->RandomScaleRange.X - 0.01f);
	TestFalse(TEXT("Standing: no seat puddle"), Standing->SeatPool->IsVisible());

	// 給 ian：番茄醬沒清掉的座位不能坐；清乾淨就可以、而且會通知
	const FVector SeatPoint(0.f, 0.f, 70.f);
	TestTrue(TEXT("Seat with ketchup is stained"), ABloodStain::IsSeatStained(W.World, SeatPoint));
	TestFalse(TEXT("Seat 1 m away is not stained"), ABloodStain::IsSeatStained(W.World, SeatPoint + FVector(100.f, 0.f, 0.f)));
	IRestaurantInteractable::Execute_Interact(Stain, nullptr, E::CleaningTool);
	FTestWorld::TickActor(Stain, Stain->MopInTime + Stain->MopStrokeTime * 0.5f, 10);
	TestTrue(TEXT("Seat still stained while mopping"), ABloodStain::IsSeatStained(W.World, SeatPoint));
	FTestWorld::TickActor(Stain, Stain->MopStrokeTime * 0.5f + 0.1f, 10);
	TestTrue(TEXT("Cleaned"), IsValid(Stain) && Stain->IsCleaned());
	TestFalse(TEXT("Cleaned seat is free again"), ABloodStain::IsSeatStained(W.World, SeatPoint));

	UStaticMeshComponent* Pool = Cast<UStaticMeshComponent>(FindComp(Stain, TEXT("Pool")));
	if (!TestNotNull(TEXT("Pool exists"), Pool)) return false;
	TestTrue(TEXT("Pointer can still hit the stain"), Pool->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);
	TestTrue(TEXT("Stain does not block the player"), Pool->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block);

	// 和 alex 桌面模式移動一樣：玩家身體膠囊（離地 10～100 cm）從血漬中間走過去
	FHitResult Hit;
	const FVector Body(-80.f, 5.f, 55.f);
	const bool bBlocked = W.World->SweepSingleByChannel(Hit, Body, Body + FVector(160.f, 0.f, 0.f), FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeCapsule(20.f, 45.f), FCollisionQueryParams(SCENE_QUERY_STAT(NeilStainTest), false));
	TestFalse(TEXT("Player can walk through the stain"), bBlocked && Hit.GetActor() == Stain);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
