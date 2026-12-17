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
#include "Interaction/FoodThrowConfig.h"
#include "Interaction/FoodThrowSubsystem.h"
#include "Interaction/ThrownFood.h"
#include "Interaction/FoodSplatComponent.h"
#include "Interaction/FoodThrowPrompt.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "GameFramework/Pawn.h"
#include "EngineUtils.h"
#include "Systems/Customer.h"

#define NEIL_FT_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace FoodThrowTests
{
	using E = ERestaurantItem;

	/** 測試用的世界（跟 ian 的 CustomerSystemTests 同樣寫法）：用 C++ 的 ARestaurantGameMode，角色才會受傷（APawn::ShouldTakeDamage） */
	struct FThrowTestWorld
	{
		FTestWorldWrapper Wrapper;
		UWorld* World = nullptr;

		FThrowTestWorld()
		{
			Wrapper.CreateTestWorld(EWorldType::Game);
			World = Wrapper.GetTestWorld();
			World->GetWorldSettings()->DefaultGameMode = ARestaurantGameMode::StaticClass();
			Wrapper.BeginPlayInTestWorld();
		}

		~FThrowTestWorld()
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
	T* SpawnBlueprint(FThrowTestWorld& W, const TCHAR* AssetPath, const FVector& Loc = FVector::ZeroVector, const FRotator& Rot = FRotator::ZeroRotator)
	{
		const FString ClassPath = FString::Printf(TEXT("%s.%s_C"), AssetPath, *FPaths::GetBaseFilename(AssetPath));
		UClass* Class = LoadClass<T>(nullptr, *ClassPath);
		return Class ? W.World->SpawnActor<T>(Class, Loc, Rot) : nullptr;
	}

	ACustomer* SpawnCustomer(FThrowTestWorld& W, const FVector& Loc)
	{
		return W.World->SpawnActor<ACustomer>(Loc, FRotator(0.f, 180.f, 0.f));
	}

	/** 測試用玩家：只有物品欄，放 Items、選第 0 格 */
	APawn* SpawnPlayer(FThrowTestWorld& W, std::initializer_list<E> Items)
	{
		APawn* Pawn = W.World->SpawnActor<APawn>(FVector::ZeroVector, FRotator::ZeroRotator);
		URestaurantInventoryComponent* Inventory = NewObject<URestaurantInventoryComponent>(Pawn);
		Inventory->RegisterComponent();
		for (const E Item : Items)
		{
			Inventory->AddItem(Item);
		}
		Inventory->SetSelectedSlot(0);
		return Pawn;
	}

	int32 CountItem(APawn* Pawn, E Item)
	{
		int32 N = 0;
		for (const E Slot : Pawn->FindComponentByClass<URestaurantInventoryComponent>()->GetSlots())
		{
			N += Slot == Item ? 1 : 0;
		}
		return N;
	}

	int32 CountThrown(UWorld* World)
	{
		int32 N = 0;
		for (TActorIterator<AThrownFood> It(World); It; ++It)
		{
			N += IsValid(*It) ? 1 : 0;
		}
		return N;
	}

	const FVector Eye(0.f, 0.f, 170.f);

	void Knock(ACustomer* Customer)
	{
		Customer->TakeDamage(1000.f, FDamageEvent(), nullptr, nullptr);
	}
}

using namespace FoodThrowTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowRulesTest, "Restaurant.Neil.FoodThrow.Rules", NEIL_FT_FLAGS)
bool FNeilFoodThrowRulesTest::RunTest(const FString& Parameters)
{
	for (const E Item : { E::Egg, E::Rice, E::Meat, E::Sauce, E::Coffee })
	{
		TestTrue(FString::Printf(TEXT("throwable %d"), (int32)Item), FFoodThrowRules::IsThrowable(Item));
	}
	for (const E Item : { E::None, E::Scallion, E::Vegetable, E::ChoppedScallion, E::WashedVegetable, E::EggFriedRice, E::CleaningTool })
	{
		TestFalse(FString::Printf(TEXT("not throwable %d"), (int32)Item), FFoodThrowRules::IsThrowable(Item));
	}

	FThrowTestWorld W;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowThrowTest, "Restaurant.Neil.FoodThrow.Throw", NEIL_FT_FLAGS)
bool FNeilFoodThrowThrowTest::RunTest(const FString& Parameters)
{
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	if (!TestNotNull(TEXT("config"), Config)) return false;
	for (const E Item : { E::Egg, E::Rice, E::Meat, E::Sauce, E::Coffee })
	{
		TestNotNull(FString::Printf(TEXT("style for %d"), (int32)Item), Config->FindStyle(Item));
	}
	for (const E Item : { E::Scallion, E::Vegetable })
	{
		TestNull(FString::Printf(TEXT("no style for %d"), (int32)Item), Config->FindStyle(Item));
	}
	if (const FFoodThrowStyle* Meat = Config->FindStyle(E::Meat))
	{
		for (const E Item : { E::Egg, E::Rice, E::Sauce })
		{
			const FFoodThrowStyle* Other = Config->FindStyle(Item);
			TestTrue(TEXT("meat flies slowest"), Other && Meat->FlightTime > Other->FlightTime);
		}
		TestTrue(TEXT("meat bounces off"), Meat->bBounceOff);
	}
	TestEqual(TEXT("cooldown 0.3"), Config->Cooldown, 0.3f);
	TestEqual(TEXT("VR prompt"), Config->PromptVR.ToString(), FString(TEXT("按左扳機砸下去")));
	TestEqual(TEXT("desktop prompt"), Config->PromptDesktop.ToString(), FString(TEXT("按 F 砸下去")));
	TestEqual(TEXT("VR splash prompt"), Config->PromptSplashVR.ToString(), FString(TEXT("按左扳機潑下去")));
	TestEqual(TEXT("desktop splash prompt"), Config->PromptSplashDesktop.ToString(), FString(TEXT("按 F 潑下去")));
	TestEqual(TEXT("hit damage 50"), Config->HitDamage, 50.f);
	TestEqual(TEXT("patience halves"), Config->PatienceScale, 0.5f);
	if (const FFoodThrowStyle* Coffee = Config->FindStyle(E::Coffee))
	{
		TestTrue(TEXT("coffee is splashed"), Coffee->bSplash);
		TestEqual(TEXT("coffee leaves a coffee splash"), Coffee->SplatKind, EFoodSplatKind::CoffeeSplash);
		for (const E Item : { E::Egg, E::Rice, E::Meat, E::Sauce })
		{
			TestFalse(TEXT("only coffee is splashed"), Config->FindStyle(Item) && Config->FindStyle(Item)->bSplash);
		}
	}
	// 咖啡的樣子在 C++ 預設值裡；DA_FoodThrow 存檔時還沒有咖啡，也要找得到
	TestNotNull(TEXT("coffee style even if the DA lacks it"), GetDefault<UFoodThrowConfig>()->FindStyle(E::Coffee));

	FThrowTestWorld W;
	UFoodThrowSubsystem* Throw = W.World->GetSubsystem<UFoodThrowSubsystem>();
	if (!TestNotNull(TEXT("subsystem exists in game worlds"), Throw)) return false;
	APawn* Pawn = SpawnPlayer(W, { E::Egg, E::Egg });
	ACustomer* Customer = SpawnCustomer(W, FVector(200.f, 0.f, 0.f));

	TestEqual(TEXT("target: egg + gazing customer"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, Eye), Customer);
	AThrownFood* Food = Throw->ThrowAt(Pawn, Customer);
	TestNotNull(TEXT("egg thrown"), Food);
	TestEqual(TEXT("one egg left"), CountItem(Pawn, E::Egg), 1);
	TestEqual(TEXT("hand still holds an egg"), Pawn->FindComponentByClass<URestaurantInventoryComponent>()->GetSelectedItem(), E::Egg);
	TestEqual(TEXT("one thrown food in the world"), CountThrown(W.World), 1);
	TestEqual(TEXT("thrown item is egg"), Food ? Food->GetItem() : E::None, E::Egg);
	TestTrue(TEXT("cooldown started"), FMath::IsNearlyEqual(Throw->GetCooldownLeft(), 0.3f, 0.001f));
	TestNull(TEXT("no target during cooldown"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, Eye));
	TestNull(TEXT("no throw during cooldown"), Throw->ThrowAt(Pawn, Customer));
	TestEqual(TEXT("still one egg"), CountItem(Pawn, E::Egg), 1);
	Throw->Tick(0.31f);
	TestEqual(TEXT("cooldown over"), Throw->GetCooldownLeft(), 0.f);
	TestEqual(TEXT("target again"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, Eye), Customer);

	// 拿著客人點的菜：照常送菜，不能砸
	APawn* Waiter = SpawnPlayer(W, { E::EggFriedRice });
	TestNull(TEXT("dish is not thrown"), Throw->GetThrowTargetFrom(Waiter, nullptr, Customer, Eye));
	TestNull(TEXT("dish ThrowAt refused"), Throw->ThrowAt(Waiter, Customer));
	TestEqual(TEXT("dish stays in inventory"), CountItem(Waiter, E::EggFriedRice), 1);

	// 空手、拿蔥
	TestNull(TEXT("empty hand"), Throw->GetThrowTargetFrom(SpawnPlayer(W, {}), nullptr, Customer, Eye));
	TestNull(TEXT("scallion"), Throw->GetThrowTargetFrom(SpawnPlayer(W, { E::Scallion }), nullptr, Customer, Eye));

	// 合成台正前方不能砸
	AAssemblyStation* Station = SpawnBlueprint<AAssemblyStation>(W, TEXT("/Game/Interaction/BP_AssemblyStation"), FVector(0.f, -2000.f, 0.f));
	if (Station)
	{
		const FVector Front = Station->GetActorLocation() + FVector(Station->CalculateComponentsBoundingBoxInLocalSpace(true).Max.X + 80.f, 0.f, 170.f);
		TestNull(TEXT("blocked in front of assembly"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, Front));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowFlightTest, "Restaurant.Neil.FoodThrow.Flight", NEIL_FT_FLAGS)
bool FNeilFoodThrowFlightTest::RunTest(const FString& Parameters)
{
	FThrowTestWorld W;
	UFoodThrowSubsystem* Throw = W.World->GetSubsystem<UFoodThrowSubsystem>();
	APawn* Pawn = SpawnPlayer(W, { E::Egg, E::Egg, E::Meat });
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	if (!Throw || !Customer) return false;
	const float Health = Customer->GetHealth();
	const FFoodThrowStyle* Egg = UFoodThrowConfig::Get()->FindStyle(E::Egg);
	if (!TestNotNull(TEXT("egg style"), Egg)) return false;

	AThrownFood* Food = Throw->ThrowAt(Pawn, Customer);
	if (!TestNotNull(TEXT("thrown"), Food)) return false;
	const FVector Start = Food->GetActorLocation();
	const FVector Face = AThrownFood::GetFacePoint(Customer);
	TestTrue(TEXT("face point is on the customer's head, toward the front"),
		FVector::Dist(Face, Customer->HeadHitBox->GetComponentLocation()) > 10.f && FVector::Dist(Face, Customer->HeadHitBox->GetComponentLocation()) < 30.f && (Face - Customer->HeadHitBox->GetComponentLocation()).X < 0.f);
	TestFalse(TEXT("666 hidden while flying"), Food->GetPopText()->IsVisible());

	FThrowTestWorld::TickActor(Food, Egg->FlightTime * 0.5f, 10);
	TestFalse(TEXT("halfway: not hit yet"), Food->HasHit());
	const FVector Mid = FMath::Lerp(Start, Food->GetAimPoint(), Food->GetFlightAlpha());
	TestTrue(TEXT("halfway: above the straight line (arc)"), Food->GetActorLocation().Z > Mid.Z + Egg->ArcHeight * 0.5f);
	TestTrue(TEXT("halfway: spinning"), !Food->GetActorRotation().Equals(FRotator::ZeroRotator, 5.f));

	FThrowTestWorld::TickActor(Food, Egg->FlightTime * 0.5f + 0.02f, 10);
	TestTrue(TEXT("hit"), Food->HasHit());
	TestTrue(TEXT("hit lands on the face"), FVector::Dist(Food->GetImpactLocation(), Face) < 5.f);
	TestTrue(TEXT("666 shown"), Food->GetPopText()->IsVisible());
	TestEqual(TEXT("666 text"), Food->GetPopText()->Text.ToString(), FString(TEXT("666")));
	TestTrue(TEXT("burst particles"), Food->GetBurstLiveCount() > 0);
	TestFalse(TEXT("egg is gone after the hit"), Food->GetMesh()->IsVisible());
	{
		UFoodSplatComponent* Splat = Customer->FindComponentByClass<UFoodSplatComponent>();
		TestTrue(TEXT("egg left a splat on the face"), Splat && Splat->GetSplatCount() == 1 && Splat->GetSplatKind(0) == Egg->SplatKind);
	}
	TestEqual(TEXT("hit costs 50 health"), Customer->GetHealth(), Health - 50.f);
	TestFalse(TEXT("one hit does not knock out"), Customer->IsDead());

	TWeakObjectPtr<AThrownFood> Weak = Food;
	FThrowTestWorld::TickActor(Food, 1.3f, 20);
	TestFalse(TEXT("cleaned up after 1.3 s"), Weak.IsValid() && !Weak->IsActorBeingDestroyed());

	// 飛到一半客人消失：飛到最後的位置，不當機
	Throw->Tick(1.f);
	AThrownFood* Second = Throw->ThrowAt(Pawn, Customer);
	if (!TestNotNull(TEXT("second egg"), Second)) return false;
	FThrowTestWorld::TickActor(Second, Egg->FlightTime * 0.5f, 5);
	const FVector LastAim = Second->GetAimPoint();
	Customer->Destroy();
	FThrowTestWorld::TickActor(Second, Egg->FlightTime * 0.5f + 0.02f, 5);
	TestTrue(TEXT("target gone: still hits"), Second->HasHit());
	TestTrue(TEXT("target gone: lands at last aim"), FVector::Dist(Second->GetImpactLocation(), LastAim) < 5.f);
	TWeakObjectPtr<AThrownFood> WeakSecond = Second;
	FThrowTestWorld::TickActor(Second, 1.3f, 20);
	TestFalse(TEXT("target gone: cleaned up"), WeakSecond.IsValid() && !WeakSecond->IsActorBeingDestroyed());

	// 肉：砸中後彈開
	ACustomer* Other = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	Pawn->FindComponentByClass<URestaurantInventoryComponent>()->SetSelectedSlot(2);
	Throw->Tick(1.f);
	AThrownFood* Meat = Throw->ThrowAt(Pawn, Other);
	if (!TestNotNull(TEXT("meat thrown"), Meat)) return false;
	const FFoodThrowStyle* MeatStyle = UFoodThrowConfig::Get()->FindStyle(E::Meat);
	FThrowTestWorld::TickActor(Meat, MeatStyle->FlightTime + 0.02f, 10);
	TestTrue(TEXT("meat hit"), Meat->HasHit());
	TestTrue(TEXT("meat still visible (bounces)"), Meat->GetMesh()->IsVisible());
	const FVector HitAt = Meat->GetImpactLocation();
	FThrowTestWorld::TickActor(Meat, 0.3f, 6);
	TestTrue(TEXT("meat bounced back toward the thrower"), Meat->GetActorLocation().X < HitAt.X - 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowSplatTest, "Restaurant.Neil.FoodThrow.Splat", NEIL_FT_FLAGS)
bool FNeilFoodThrowSplatTest::RunTest(const FString& Parameters)
{
	using K = EFoodSplatKind;
	FThrowTestWorld W;
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	if (!Customer) return false;
	UFoodSplatComponent* Splat = UFoodSplatComponent::FindOrAdd(Customer);
	if (!TestNotNull(TEXT("FindOrAdd"), Splat)) return false;
	TestEqual(TEXT("FindOrAdd returns the same one"), UFoodSplatComponent::FindOrAdd(Customer), Splat);

	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	for (const K Kind : { K::CoffeeSplash, K::EggFace, K::RiceCoat, K::Handprint, K::SauceDrip })
	{
		Splat->AddSplat(Kind);
		const int32 Last = Splat->GetSplatCount() - 1;
		TestTrue(FString::Printf(TEXT("kind %d has parts"), (int32)Kind), Splat->GetSplatPartCount(Last) > 0);
		for (int32 p = 0; p < Splat->GetSplatPartCount(Last); ++p)
		{
			UStaticMeshComponent* Part = Splat->GetSplatPart(Last, p);
			TestTrue(TEXT("part visible"), Part && Part->IsVisible() && Part->GetStaticMesh() != nullptr);
			TestTrue(TEXT("part has no collision"), Part && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestTrue(TEXT("part near the head"), Part && FVector::Dist(Part->GetComponentLocation(), Customer->HeadHitBox->GetComponentLocation()) < 40.f);
			TestTrue(TEXT("part is small (bone scale not applied)"), Part && Part->Bounds.SphereRadius < 20.f);
		}
	}
	TestEqual(TEXT("max 3 splats"), Splat->GetSplatCount(), Config->MaxSplats);
	TestEqual(TEXT("oldest (egg) removed first"), Splat->GetSplatKind(0), K::RiceCoat);
	TestEqual(TEXT("newest is sauce"), Splat->GetSplatKind(2), K::SauceDrip);

	// 跟著客人動
	UStaticMeshComponent* Part = Splat->GetSplatPart(2, 0);
	const FVector Before = Part->GetComponentLocation();
	Customer->AddActorWorldOffset(FVector(0.f, 100.f, 0.f));
	Splat->TickComponent(0.01f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("follows the customer"), FVector::Dist(Part->GetComponentLocation(), Before + FVector(0.f, 100.f, 0.f)) < 1.f);

	// 淡出、消失
	Splat->TickComponent(Config->SplatLife - Config->SplatFadeTime * 0.5f - 0.01f, LEVELTICK_All, nullptr);
	const float Opacity = Splat->GetSplatOpacity(0);
	TestTrue(TEXT("fading"), Opacity > 0.f && Opacity < 1.f);
	Splat->TickComponent(Config->SplatFadeTime, LEVELTICK_All, nullptr);
	TestEqual(TEXT("gone after SplatLife"), Splat->GetSplatCount(), 0);
	TestFalse(TEXT("part destroyed"), IsValid(Part) && Part->IsRegistered());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowPromptTest, "Restaurant.Neil.FoodThrow.Prompt", NEIL_FT_FLAGS)
bool FNeilFoodThrowPromptTest::RunTest(const FString& Parameters)
{
	FThrowTestWorld W;
	UFoodThrowSubsystem* Throw = W.World->GetSubsystem<UFoodThrowSubsystem>();
	APawn* Pawn = SpawnPlayer(W, { E::Egg, E::EggFriedRice });
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	if (!Throw || !Customer) return false;
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();

	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, Eye, false);
	AFoodThrowPrompt* Prompt = Throw->GetPrompt();
	if (!TestNotNull(TEXT("prompt spawned"), Prompt)) return false;
	TestTrue(TEXT("egg + gazing customer: prompt shown"), Prompt->IsShowing());
	TestEqual(TEXT("desktop text"), Prompt->GetShownText().ToString(), Config->PromptDesktop.ToString());
	TestTrue(TEXT("prompt next to the head"), FVector::Dist(Prompt->GetActorLocation(), Customer->HeadHitBox->GetComponentLocation()) < 60.f);
	const FVector ToEye = (Eye - Prompt->GetActorLocation()).GetSafeNormal();
	TestTrue(TEXT("prompt faces the player"), FVector::DotProduct(Prompt->GetActorForwardVector(), ToEye) > 0.9f);

	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, Eye, true);
	TestEqual(TEXT("VR text"), Prompt->GetShownText().ToString(), Config->PromptVR.ToString());
	{
		APawn* Barista = SpawnPlayer(W, { E::Coffee });
		Throw->UpdatePromptFrom(Barista, nullptr, Customer, Eye, true);
		TestEqual(TEXT("coffee: VR splash text"), Prompt->GetShownText().ToString(), Config->PromptSplashVR.ToString());
		Throw->UpdatePromptFrom(Barista, nullptr, Customer, Eye, false);
		TestEqual(TEXT("coffee: desktop splash text"), Prompt->GetShownText().ToString(), Config->PromptSplashDesktop.ToString());
	}

	// 換成做好的菜：同一幀就藏起來
	Pawn->FindComponentByClass<URestaurantInventoryComponent>()->SetSelectedSlot(1);
	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, Eye, true);
	TestFalse(TEXT("dish selected: hidden"), Prompt->IsShowing());
	Pawn->FindComponentByClass<URestaurantInventoryComponent>()->SetSelectedSlot(0);

	Throw->UpdatePromptFrom(Pawn, nullptr, nullptr, Eye, true);
	TestFalse(TEXT("not looking at a customer: hidden"), Prompt->IsShowing());

	// 合成台：正前方藏起來，側面照常
	AAssemblyStation* Station = SpawnBlueprint<AAssemblyStation>(W, TEXT("/Game/Interaction/BP_AssemblyStation"), FVector(0.f, -2000.f, 0.f));
	if (TestNotNull(TEXT("assembly"), Station))
	{
		const FBox Local = Station->CalculateComponentsBoundingBoxInLocalSpace(true);
		const FVector O = Station->GetActorLocation();
		Throw->UpdatePromptFrom(Pawn, nullptr, Customer, O + FVector(Local.Max.X + 100.f, 0.f, 170.f), true);
		TestFalse(TEXT("in front of assembly: hidden"), Prompt->IsShowing());
		Throw->UpdatePromptFrom(Pawn, nullptr, Customer, O + FVector(0.f, Local.Max.Y + 80.f, 170.f), true);
		TestTrue(TEXT("beside assembly: shown"), Prompt->IsShowing());
	}

	// 丟出去之後冷卻中藏起來
	Throw->ThrowAt(Pawn, Customer);
	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, Eye, true);
	TestFalse(TEXT("cooldown: hidden"), Prompt->IsShowing());

	// 客人被打倒
	Throw->Tick(1.f);
	Knock(Customer);
	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, Eye, true);
	TestFalse(TEXT("knocked out: hidden"), Prompt->IsShowing());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowCoffeeTest, "Restaurant.Neil.FoodThrow.Coffee", NEIL_FT_FLAGS)
bool FNeilFoodThrowCoffeeTest::RunTest(const FString& Parameters)
{
	FThrowTestWorld W;
	UFoodThrowSubsystem* Throw = W.World->GetSubsystem<UFoodThrowSubsystem>();
	APawn* Pawn = SpawnPlayer(W, { E::Coffee });
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	const FFoodThrowStyle* Style = UFoodThrowConfig::Get()->FindStyle(E::Coffee);
	if (!Throw || !Customer || !TestNotNull(TEXT("coffee style"), Style)) return false;
	const float Health = Customer->GetHealth();

	TestEqual(TEXT("coffee: target"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, Eye), Customer);
	AThrownFood* Splash = Throw->ThrowAt(Pawn, Customer);
	if (!TestNotNull(TEXT("coffee splashed"), Splash)) return false;
	TestEqual(TEXT("cup used up"), CountItem(Pawn, E::Coffee), 0);
	TestTrue(TEXT("flies as liquid, not the cup"), Splash->GetMesh()->GetStaticMesh() && Splash->GetMesh()->GetStaticMesh()->GetName() == TEXT("Sphere"));
	FThrowTestWorld::TickActor(Splash, Style->FlightTime * 0.5f, 10);
	TestTrue(TEXT("liquid trail while flying"), Splash->GetBurstLiveCount() > 0);
	FThrowTestWorld::TickActor(Splash, Style->FlightTime * 0.5f + 0.02f, 10);
	TestTrue(TEXT("coffee hit"), Splash->HasHit());
	TestFalse(TEXT("liquid gone after the hit"), Splash->GetMesh()->IsVisible());
	UFoodSplatComponent* Splat = Customer->FindComponentByClass<UFoodSplatComponent>();
	TestTrue(TEXT("coffee splash on the face"), Splat && Splat->GetSplatCount() == 1 && Splat->GetSplatKind(0) == EFoodSplatKind::CoffeeSplash);
	TestEqual(TEXT("coffee costs 50 health"), Customer->GetHealth(), Health - 50.f);
	TestTrue(TEXT("666 shown"), Splash->GetPopText()->IsVisible());

	// 第二下打倒；倒下的客人不能再當目標
	Throw->Tick(1.f);
	APawn* Second = SpawnPlayer(W, { E::Egg });
	AThrownFood* Egg = Throw->ThrowAt(Second, Customer);
	if (!TestNotNull(TEXT("second throw"), Egg)) return false;
	FThrowTestWorld::TickActor(Egg, 0.6f, 12);
	TestTrue(TEXT("two hits knock out"), Customer->IsDead());
	Throw->Tick(1.f);
	TestNull(TEXT("knocked out: no target"), Throw->GetThrowTargetFrom(SpawnPlayer(W, { E::Egg }), nullptr, Customer, Eye));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowDemoTest, "Restaurant.Neil.FoodThrow.Demo", NEIL_FT_FLAGS)
bool FNeilFoodThrowDemoTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("demo is off by default"), GetDefault<UFoodThrowConfig>()->DemoInterval, 0.f);
	TestEqual(TEXT("demo is off in DA_FoodThrow"), UFoodThrowConfig::Get()->DemoInterval, 0.f);

	FThrowTestWorld W;
	UFoodThrowSubsystem* Throw = W.World->GetSubsystem<UFoodThrowSubsystem>();
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	if (!Throw || !Customer) return false;
	AThrownFood* Food = Throw->DemoThrow(E::Sauce, Customer);
	if (!TestNotNull(TEXT("demo throw"), Food)) return false;
	TestEqual(TEXT("demo item"), Food->GetItem(), E::Sauce);
	TestTrue(TEXT("starts in front of the customer"),
		FVector::DotProduct(Food->GetActorLocation() - Customer->GetActorLocation(), Customer->GetActorForwardVector()) > 150.f);
	const float DemoHealth = Customer->GetHealth();
	FThrowTestWorld::TickActor(Food, 0.6f, 12);
	TestTrue(TEXT("demo hits"), Food->HasHit());
	TestEqual(TEXT("demo does not hurt"), Customer->GetHealth(), DemoHealth);
	TestNull(TEXT("demo refuses scallion"), Throw->DemoThrow(E::Scallion, Customer));
	return true;
}

#endif
