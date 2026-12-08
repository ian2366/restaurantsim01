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
	FTestWorld::TickActor(Board, 0.5f);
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
	TestEqual(TEXT("Dirty bowl -> clean bowl"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::DirtyBowl)), Name(E::CleanBowl));
	TestEqual(TEXT("Egg unchanged"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Egg)), Name(E::Egg));
	FTestWorld::TickActor(Sink, 0.5f);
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
	TestFalse(TEXT("Vegetable hidden at start"), Visible(Sink, TEXT("Veg_A")));
	TestFalse(TEXT("Water stream off at start"), Visible(Sink, TEXT("WaterStream")));

	TestEqual(TEXT("Scrub 1 keeps vegetable"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Vegetable)), Name(E::Vegetable));
	TestTrue(TEXT("Vegetable shows in sink"), Visible(Sink, TEXT("Veg_A")));
	TestFalse(TEXT("Bowl not shown for vegetable"), Visible(Sink, TEXT("Bowl")));
	TestTrue(TEXT("Water runs during action"), Visible(Sink, TEXT("WaterStream")));
	FTestWorld::TickActor(Sink, 1.f);
	TestFalse(TEXT("Water stops after action"), Visible(Sink, TEXT("WaterStream")));
	TestEqual(TEXT("Scrub 2 -> washed"), Name(IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::Vegetable)), Name(E::WashedVegetable));
	TestFalse(TEXT("Vegetable gone when done"), Visible(Sink, TEXT("Veg_A")));

	IRestaurantInteractable::Execute_Interact(Sink, nullptr, E::DirtyBowl);
	TestTrue(TEXT("Dirty bowl shows in sink"), Visible(Sink, TEXT("Bowl")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilBoardBlueprintTest, "Restaurant.Neil.Blueprint.CuttingBoard", NEIL_TEST_FLAGS)
bool FNeilBoardBlueprintTest::RunTest(const FString& Parameters)
{
	FTestWorld W;
	AFoodProcessorStation* Board = SpawnBlueprint<AFoodProcessorStation>(W, TEXT("/Game/Interaction/BP_CuttingBoard"));
	if (!TestNotNull(TEXT("BP_CuttingBoard loads"), Board)) return false;
	TestTrue(TEXT("Kind is Chop"), Board->Kind == EFoodProcessKind::Chop);
	TestFalse(TEXT("Scallion hidden at start"), Visible(Board, TEXT("Scallion_Stalk")));

	USceneComponent* Blade = FindComp(Board, TEXT("KnifeBlade"));
	if (!TestNotNull(TEXT("Knife exists"), Blade)) return false;
	const float BladeZ = Blade->GetRelativeLocation().Z;
	IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion);
	TestTrue(TEXT("Scallion on board while chopping"), Visible(Board, TEXT("Scallion_Stalk")));
	FTestWorld::TickActor(Board, Board->ActionAnimDuration * 0.5f, 1);
	TestTrue(TEXT("Knife goes down mid-chop"), Blade->GetRelativeLocation().Z < BladeZ - 3.f);
	FTestWorld::TickActor(Board, 1.f);
	TestTrue(TEXT("Knife back up after chop"), FMath::IsNearlyEqual(Blade->GetRelativeLocation().Z, BladeZ, 0.01f));

	IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion);
	TestEqual(TEXT("Chop 3 -> chopped scallion"), Name(IRestaurantInteractable::Execute_Interact(Board, nullptr, E::Scallion)), Name(E::ChoppedScallion));
	TestFalse(TEXT("Scallion gone when done"), Visible(Board, TEXT("Scallion_Stalk")));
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
	TestFalse(TEXT("Ingredients hidden after assembling"), Station->IngredientDisplay0->IsVisible());
	FTestWorld::TickActor(Station, 1.f);
	TestEqual(TEXT("Taken dish"), Name(IRestaurantInteractable::Execute_Interact(Station, nullptr, E::None)), Name(E::EggFriedRice));
	TestFalse(TEXT("Dish hidden after taking"), Station->DishDisplay->IsVisible());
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
	IRestaurantInteractable::Execute_Interact(Stain, nullptr, E::CleaningTool);
	FTestWorld::TickActor(Stain, 1.f);
	TestFalse(TEXT("Cleaned stain is gone"), IsValid(Stain));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
