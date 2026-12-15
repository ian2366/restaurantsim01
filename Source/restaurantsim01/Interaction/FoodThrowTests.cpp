// 砸食材的自動化測試（neil）。Session Frontend → Automation 搜尋「Restaurant.Neil.FoodThrow」。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/DamageEvents.h"
#include "GameFramework/WorldSettings.h"
#include "Tests/AutomationCommon.h"
#include "Core/RestaurantGameMode.h"
#include "Components/SphereComponent.h"
#include "Interaction/AssemblyStation.h"
#include "Interaction/FoodThrowRules.h"
#include "Systems/Customer.h"

#define NEIL_FT_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace FoodThrowTests
{
	using E = ERestaurantItem;

	/** 測試用的世界（跟 ian 的 CustomerSystemTests 同樣寫法）：用 C++ 的 ARestaurantGameMode，角色才會受傷（APawn::ShouldTakeDamage） */
	struct FTestWorld
	{
		FTestWorldWrapper Wrapper;
		UWorld* World = nullptr;

		FTestWorld()
		{
			Wrapper.CreateTestWorld(EWorldType::Game);
			World = Wrapper.GetTestWorld();
			World->GetWorldSettings()->DefaultGameMode = ARestaurantGameMode::StaticClass();
			Wrapper.BeginPlayInTestWorld();
		}

		~FTestWorld()
		{
			Wrapper.DestroyTestWorld(false);
		}

		static void TickActor(AActor* Actor, float Seconds, int32 Steps = 10)
		{
			for (int32 i = 0; i < Steps && IsValid(Actor) && Actor->IsActorTickEnabled(); ++i)
			{
				Actor->Tick(Seconds / Steps);
			}
		}
	};

	template <typename T>
	T* SpawnBlueprint(FTestWorld& W, const TCHAR* AssetPath, const FVector& Loc = FVector::ZeroVector, const FRotator& Rot = FRotator::ZeroRotator)
	{
		const FString ClassPath = FString::Printf(TEXT("%s.%s_C"), AssetPath, *FPaths::GetBaseFilename(AssetPath));
		UClass* Class = LoadClass<T>(nullptr, *ClassPath);
		return Class ? W.World->SpawnActor<T>(Class, Loc, Rot) : nullptr;
	}

	ACustomer* SpawnCustomer(FTestWorld& W, const FVector& Loc)
	{
		return W.World->SpawnActor<ACustomer>(Loc, FRotator(0.f, 180.f, 0.f));
	}

	void Knock(ACustomer* Customer)
	{
		Customer->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
	}
}

using namespace FoodThrowTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowRulesTest, "Restaurant.Neil.FoodThrow.Rules", NEIL_FT_FLAGS)
bool FNeilFoodThrowRulesTest::RunTest(const FString& Parameters)
{
	for (const E Item : { E::Egg, E::Rice, E::Meat, E::Sauce })
	{
		TestTrue(FString::Printf(TEXT("throwable %d"), (int32)Item), FFoodThrowRules::IsThrowable(Item));
	}
	for (const E Item : { E::None, E::Scallion, E::Vegetable, E::Coffee, E::ChoppedScallion, E::WashedVegetable, E::EggFriedRice, E::CleaningTool })
	{
		TestFalse(FString::Printf(TEXT("not throwable %d"), (int32)Item), FFoodThrowRules::IsThrowable(Item));
	}

	FTestWorld W;
	ACustomer* A = SpawnCustomer(W, FVector(300.f, 0.f, 0.f));
	ACustomer* B = SpawnCustomer(W, FVector(300.f, 200.f, 0.f));
	AActor* Other = W.World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("customers spawn"), A) || !TestNotNull(TEXT("customer B"), B)) return false;

	TestEqual(TEXT("pointer wins over gaze"), FFoodThrowRules::ResolveTarget(A, B), A);
	TestEqual(TEXT("gaze when no pointer"), FFoodThrowRules::ResolveTarget(nullptr, B), B);
	TestEqual(TEXT("component -> owner"), FFoodThrowRules::ResolveTarget(A->HeadHitBox, nullptr), A);
	TestNull(TEXT("non-customer"), FFoodThrowRules::ResolveTarget(Other, nullptr));
	TestNull(TEXT("nothing"), FFoodThrowRules::ResolveTarget(nullptr, nullptr));
	Knock(B);
	TestTrue(TEXT("B knocked out"), B->IsDead());
	TestNull(TEXT("knocked out customer is not a target"), FFoodThrowRules::ResolveTarget(nullptr, B));

	// 合成台正前方
	AAssemblyStation* Station = SpawnBlueprint<AAssemblyStation>(W, TEXT("/Game/Interaction/BP_AssemblyStation"), FVector(0.f, -2000.f, 0.f));
	if (!TestNotNull(TEXT("BP_AssemblyStation loads"), Station)) return false;
	const FBox Local = Station->CalculateComponentsBoundingBoxInLocalSpace(true);
	const float Bx = Local.Max.X;
	const float By = Local.Max.Y;
	const FVector O = Station->GetActorLocation();
	TestTrue(TEXT("front 100 cm: blocked"), FFoodThrowRules::IsInFrontOf(Station, O + FVector(Bx + 100.f, 0.f, 170.f), 150.f, 20.f));
	TestFalse(TEXT("front 170 cm: free"), FFoodThrowRules::IsInFrontOf(Station, O + FVector(Bx + 170.f, 0.f, 170.f), 150.f, 20.f));
	TestFalse(TEXT("behind: free"), FFoodThrowRules::IsInFrontOf(Station, O + FVector(Local.Min.X - 100.f, 0.f, 170.f), 150.f, 20.f));
	TestFalse(TEXT("side: free"), FFoodThrowRules::IsInFrontOf(Station, O + FVector(0.f, By + 60.f, 170.f), 150.f, 20.f));
	TestTrue(TEXT("front corner within margin: blocked"), FFoodThrowRules::IsInFrontOf(Station, O + FVector(Bx + 50.f, By + 10.f, 170.f), 150.f, 20.f));
	TestTrue(TEXT("world query finds it"), FFoodThrowRules::IsBlockedByAssembly(W.World, O + FVector(Bx + 100.f, 0.f, 170.f), 150.f, 20.f));
	TestFalse(TEXT("world query far away"), FFoodThrowRules::IsBlockedByAssembly(W.World, FVector(5000.f, 5000.f, 170.f), 150.f, 20.f));

	Station->SetActorRotation(FRotator(0.f, 90.f, 0.f));
	TestTrue(TEXT("rotated 90: front is +Y"), FFoodThrowRules::IsInFrontOf(Station, O + FVector(0.f, Bx + 100.f, 170.f), 150.f, 20.f));
	TestFalse(TEXT("rotated 90: old front is side"), FFoodThrowRules::IsInFrontOf(Station, O + FVector(Bx + 100.f, 0.f, 170.f), 150.f, 20.f));
	return true;
}

#endif
