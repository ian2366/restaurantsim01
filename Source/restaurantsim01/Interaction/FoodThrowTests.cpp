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
#include "Interaction/FoodSplatTextures.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Interaction/FoodThrowPrompt.h"
#include "Sound/SoundBase.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "GameFramework/Pawn.h"
#include "EngineUtils.h"
#include "Systems/Customer.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"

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

	const FVector ThrowTestEye(0.f, 0.f, 170.f);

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

	// ian 的 ACustomer::ScalePatience 已進 main：用名字找得到、呼叫得到（乘 1 不改耐心）
	TestTrue(TEXT("ian's ScalePatience is found and called"), FFoodThrowRules::ScalePatience(A, 1.f));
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
	// 一般食材（飯）：丟一個少一個。蛋是無限丟，見 EggUnlimited
	APawn* Pawn = SpawnPlayer(W, { E::Rice, E::Rice });
	ACustomer* Customer = SpawnCustomer(W, FVector(200.f, 0.f, 0.f));

	TestEqual(TEXT("target: rice + gazing customer"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, ThrowTestEye), Customer);
	AThrownFood* Food = Throw->ThrowAt(Pawn, Customer);
	TestNotNull(TEXT("rice thrown"), Food);
	TestEqual(TEXT("one rice left"), CountItem(Pawn, E::Rice), 1);
	TestEqual(TEXT("hand still holds rice"), Pawn->FindComponentByClass<URestaurantInventoryComponent>()->GetSelectedItem(), E::Rice);
	TestEqual(TEXT("one thrown food in the world"), CountThrown(W.World), 1);
	TestEqual(TEXT("thrown item is rice"), Food ? Food->GetItem() : E::None, E::Rice);
	TestTrue(TEXT("cooldown started"), FMath::IsNearlyEqual(Throw->GetCooldownLeft(), 0.3f, 0.001f));
	TestNull(TEXT("no target during cooldown"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, ThrowTestEye));
	TestNull(TEXT("no throw during cooldown"), Throw->ThrowAt(Pawn, Customer));
	TestEqual(TEXT("still one rice"), CountItem(Pawn, E::Rice), 1);
	Throw->Tick(0.31f);
	TestEqual(TEXT("cooldown over"), Throw->GetCooldownLeft(), 0.f);
	TestEqual(TEXT("target again"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, ThrowTestEye), Customer);

	// 拿著客人點的菜：照常送菜，不能砸
	APawn* Waiter = SpawnPlayer(W, { E::EggFriedRice });
	TestNull(TEXT("dish is not thrown"), Throw->GetThrowTargetFrom(Waiter, nullptr, Customer, ThrowTestEye));
	TestNull(TEXT("dish ThrowAt refused"), Throw->ThrowAt(Waiter, Customer));
	TestEqual(TEXT("dish stays in inventory"), CountItem(Waiter, E::EggFriedRice), 1);

	// 空手、拿蔥
	TestNull(TEXT("empty hand"), Throw->GetThrowTargetFrom(SpawnPlayer(W, {}), nullptr, Customer, ThrowTestEye));
	TestNull(TEXT("scallion"), Throw->GetThrowTargetFrom(SpawnPlayer(W, { E::Scallion }), nullptr, Customer, ThrowTestEye));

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
	// 一般食材（飯）：扣 50 血、跳 666。蛋的規則見 EggUnlimited
	APawn* Pawn = SpawnPlayer(W, { E::Rice, E::Rice, E::Meat });
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	if (!Throw || !Customer) return false;
	const float Health = Customer->GetHealth();
	const FFoodThrowStyle* Egg = UFoodThrowConfig::Get()->FindStyle(E::Rice);
	if (!TestNotNull(TEXT("rice style"), Egg)) return false;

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
	TestTrue(TEXT("halfway: flies straight at the face, no arc"), FVector::Dist(Food->GetActorLocation(), Mid) < 1.f);
	TestTrue(TEXT("halfway: spinning"), !Food->GetActorRotation().Equals(FRotator::ZeroRotator, 5.f));

	FThrowTestWorld::TickActor(Food, Egg->FlightTime * 0.5f + 0.02f, 10);
	TestTrue(TEXT("hit"), Food->HasHit());
	TestTrue(TEXT("hit lands on the face"), FVector::Dist(Food->GetImpactLocation(), Face) < 5.f);
	TestTrue(TEXT("666 shown"), Food->GetPopText()->IsVisible());
	TestEqual(TEXT("666 text"), Food->GetPopText()->Text.ToString(), FString(TEXT("666")));
	TestTrue(TEXT("burst particles"), Food->GetBurstLiveCount() > 0);
	TestFalse(TEXT("rice is gone after the hit"), Food->GetMesh()->IsVisible());
	{
		UFoodSplatComponent* Splat = Customer->FindComponentByClass<UFoodSplatComponent>();
		TestTrue(TEXT("rice left a splat on the face"), Splat && Splat->GetSplatCount() == 1 && Splat->GetSplatKind(0) == Egg->SplatKind);
	}
	TestEqual(TEXT("hit costs 50 health"), Customer->GetHealth(), Health - 50.f);
	TestFalse(TEXT("one hit does not knock out"), Customer->IsDead());

	TWeakObjectPtr<AThrownFood> Weak = Food;
	FThrowTestWorld::TickActor(Food, 1.3f, 20);
	TestFalse(TEXT("cleaned up after 1.3 s"), Weak.IsValid() && !Weak->IsActorBeingDestroyed());

	// 飛到一半客人消失：飛到最後的位置，不當機
	Throw->Tick(1.f);
	AThrownFood* Second = Throw->ThrowAt(Pawn, Customer);
	if (!TestNotNull(TEXT("second rice"), Second)) return false;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowEggTest, "Restaurant.Neil.FoodThrow.EggUnlimited", NEIL_FT_FLAGS)
bool FNeilFoodThrowEggTest::RunTest(const FString& Parameters)
{
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	const FFoodThrowHitRule Egg = Config->GetHitRule(E::Egg);
	TestTrue(TEXT("egg: unlimited"), Egg.bUnlimited);
	TestEqual(TEXT("egg: 1 damage"), Egg.Damage, 1.f);
	TestFalse(TEXT("egg: does not lower patience"), Egg.bScalesPatience);
	TestEqual(TEXT("egg: 0.1 s cooldown"), Egg.Cooldown, 0.1f);
	TestEqual(TEXT("egg: pops -1"), Egg.PopText, FString(TEXT("-1")));
	// 純紅、不要太亮：座位區燈光很強，帶一點綠藍或太亮都會被洗成粉紅
	TestTrue(TEXT("egg: -1 is pure red"), Egg.PopColor.R >= 90 && Egg.PopColor.R <= 150 && Egg.PopColor.G <= 5 && Egg.PopColor.B <= 5);
	TestTrue(TEXT("egg: -1s scatter"), Egg.PopScatter > 3.f);
	TestTrue(TEXT("egg: several meme sounds"), Egg.MemeSounds.Num() >= 3);
	for (const TSoftObjectPtr<USoundBase>& Sound : Egg.MemeSounds)
	{
		TestNotNull(*FString::Printf(TEXT("meme sound loads: %s"), *Sound.ToString()), Sound.LoadSynchronous());
	}
	// DA_FoodThrow 存檔時還沒有 HitRules，也要拿到蛋的規則
	TestTrue(TEXT("egg rule even if the DA lacks it"), GetDefault<UFoodThrowConfig>()->GetHitRule(E::Egg).bUnlimited);
	// 其他食材照舊
	for (const E Item : { E::Rice, E::Meat, E::Sauce, E::Coffee })
	{
		const FFoodThrowHitRule R = Config->GetHitRule(Item);
		const FString N = FString::Printf(TEXT("item %d"), (int32)Item);
		TestFalse(*(N + TEXT(": used up")), R.bUnlimited);
		TestEqual(*(N + TEXT(": 50 damage")), R.Damage, Config->HitDamage);
		TestTrue(*(N + TEXT(": lowers patience")), R.bScalesPatience);
		TestEqual(*(N + TEXT(": normal cooldown")), R.Cooldown, Config->Cooldown);
		TestEqual(*(N + TEXT(": pops 666")), R.PopText, FString(TEXT("666")));
		TestEqual(*(N + TEXT(": no meme sounds")), R.MemeSounds.Num(), 0);
	}

	FThrowTestWorld W;
	UFoodThrowSubsystem* Throw = W.World->GetSubsystem<UFoodThrowSubsystem>();
	APawn* Pawn = SpawnPlayer(W, { E::Egg });
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	if (!Throw || !Customer) return false;
	const float Health = Customer->GetHealth();
	const float Patience = Customer->GetRemainingPatience();
	const FFoodThrowStyle* Style = Config->FindStyle(E::Egg);
	if (!TestNotNull(TEXT("egg style"), Style)) return false;

	TArray<FVector> Pops;
	USoundBase* LastMeme = nullptr;
	bool bRepeated = false;
	constexpr int32 Throws = 6;
	for (int32 i = 0; i < Throws; ++i)
	{
		AThrownFood* Food = Throw->ThrowAt(Pawn, Customer);
		if (!TestNotNull(*FString::Printf(TEXT("egg %d thrown"), i), Food)) return false;
		TestEqual(*FString::Printf(TEXT("egg %d: still holding the egg"), i), CountItem(Pawn, E::Egg), 1);
		TestTrue(*FString::Printf(TEXT("egg %d: cooldown %.2f"), i, Throw->GetCooldownLeft()), FMath::IsNearlyEqual(Throw->GetCooldownLeft(), Egg.Cooldown, 0.001f));
		TestNull(*FString::Printf(TEXT("egg %d: no second egg during cooldown"), i), Throw->ThrowAt(Pawn, Customer));
		FThrowTestWorld::TickActor(Food, Style->FlightTime + 0.02f, 10);
		TestTrue(*FString::Printf(TEXT("egg %d hit"), i), Food->HasHit());
		TestEqual(*FString::Printf(TEXT("egg %d: -1"), i), Food->GetPopText()->Text.ToString(), FString(TEXT("-1")));
		TestTrue(*FString::Printf(TEXT("egg %d: -1 shown"), i), Food->GetPopText()->IsVisible());
		TestTrue(*FString::Printf(TEXT("egg %d: -1 is red"), i), Food->GetPopText()->TextRenderColor == Egg.PopColor);
		TestTrue(*FString::Printf(TEXT("egg %d: -1 next to the face"), i), FVector::Dist(Food->GetPopText()->GetComponentLocation(), AThrownFood::GetFacePoint(Customer)) < 60.f);
		Pops.Add(Food->GetPopText()->GetComponentLocation());
		USoundBase* Meme = Food->GetPlayedMemeSound();
		TestTrue(*FString::Printf(TEXT("egg %d: played a meme sound"), i), Meme && Egg.MemeSounds.ContainsByPredicate([Meme](const TSoftObjectPtr<USoundBase>& S) { return S.Get() == Meme; }));
		bRepeated |= (Meme && Meme == LastMeme);
		LastMeme = Meme;
		Throw->Tick(Egg.Cooldown + 0.01f);
	}
	TestEqual(TEXT("each egg costs 1 health"), Customer->GetHealth(), Health - Throws);
	TestFalse(TEXT("eggs alone do not knock out"), Customer->IsDead());
	TestEqual(TEXT("eggs do not lower patience"), Customer->GetRemainingPatience(), Patience);
	TestFalse(TEXT("meme sound never plays twice in a row"), bRepeated);
	int32 Apart = 0;
	for (int32 i = 1; i < Pops.Num(); ++i)
	{
		Apart += FVector::Dist(Pops[i], Pops[i - 1]) > 2.f ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("-1s do not stack on one spot (%d of %d apart)"), Apart, Pops.Num() - 1), Apart >= Pops.Num() - 2);

	// 冷卻中提示藏起來、冷卻完又出現
	Throw->ThrowAt(Pawn, Customer);
	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, ThrowTestEye, true);
	TestFalse(TEXT("egg cooldown: prompt hidden"), Throw->GetPrompt()->IsShowing());
	Throw->Tick(Egg.Cooldown + 0.01f);
	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, ThrowTestEye, true);
	TestTrue(TEXT("after egg cooldown: prompt back"), Throw->GetPrompt()->IsShowing());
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
		// 痕跡是一層剛好包住頭的薄球殼，把圖從臉正前方投影上去（順著頭的弧度，不會浮起來）
		UStaticMeshComponent* Shell = Splat->GetSplatShell(Last);
		const FString K = FString::Printf(TEXT("kind %d"), (int32)Kind);
		if (!TestNotNull(*(K + TEXT(": shell")), Shell)) continue;
		TestTrue(*(K + TEXT(": shell visible")), Shell->IsRegistered() && Shell->IsVisible() && Shell->GetStaticMesh() != nullptr);
		TestTrue(*(K + TEXT(": no collision, no shadow")), Shell->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Shell->CastShadow);
		UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Shell->GetMaterial(0));
		UTexture* Tex = nullptr;
		float Width = 0.f;
		TestTrue(*(K + TEXT(": material has the splat picture")), MID && MID->GetTextureParameterValue(FName(TEXT("Splat")), Tex) && Tex == FFoodSplatTextures::Get(Kind));
		TestTrue(*(K + TEXT(": picture width in sphere units")), MID && MID->GetScalarParameterValue(FName(TEXT("Width")), Width)
			&& FMath::IsNearlyEqual(Width, UFoodSplatComponent::GetPictureHalfWidth(Kind) * 50.f / UFoodSplatComponent::ShellRadius, 0.01f));
		const FVector Head = Customer->HeadHitBox->GetComponentLocation();
		TestTrue(*(K + TEXT(": shell is centred on the head")), FVector::Dist(Shell->GetComponentLocation(), Head) < 0.5f);
		TestTrue(FString::Printf(TEXT("%s: shell sits just on the face (radius %.1f)"), *K, Shell->Bounds.SphereRadius), FMath::Abs(Shell->Bounds.SphereRadius - 20.8f) < 0.5f);
		TestTrue(*(K + TEXT(": picture faces the customer's front")), (Shell->GetForwardVector() | Customer->GetActorForwardVector()) > 0.99f);
		TestTrue(*(K + TEXT(": picture is upright")), (Shell->GetUpVector() | FVector::UpVector) > 0.99f);
	}
	TestEqual(TEXT("max 3 splats"), Splat->GetSplatCount(), Config->MaxSplats);
	TestEqual(TEXT("oldest (egg) removed first"), Splat->GetSplatKind(0), K::RiceCoat);
	TestEqual(TEXT("newest is sauce"), Splat->GetSplatKind(2), K::SauceDrip);

	// 跟著客人動
	UStaticMeshComponent* Part = Splat->GetSplatShell(2);
	if (!TestNotNull(TEXT("newest shell"), Part)) return false;
	const FVector Before = Part->GetComponentLocation();
	Customer->AddActorWorldOffset(FVector(0.f, 100.f, 0.f));
	Splat->TickComponent(0.01f, LEVELTICK_All, nullptr);
	TestTrue(TEXT("follows the customer"), FVector::Dist(Part->GetComponentLocation(), Before + FVector(0.f, 100.f, 0.f)) < 1.f);
	TestTrue(TEXT("newer splats draw on top"), Splat->GetSplatShell(2)->TranslucencySortPriority > Splat->GetSplatShell(1)->TranslucencySortPriority
		&& Splat->GetSplatShell(1)->TranslucencySortPriority > Splat->GetSplatShell(0)->TranslucencySortPriority);

	// 淡出、消失
	Splat->TickComponent(Config->SplatLife - Config->SplatFadeTime * 0.5f - 0.01f, LEVELTICK_All, nullptr);
	const float Opacity = Splat->GetSplatOpacity(0);
	TestTrue(TEXT("fading"), Opacity > 0.f && Opacity < 1.f);
	{
		float MatOpacity = -1.f;
		const UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Splat->GetSplatShell(0)->GetMaterial(0));
		TestTrue(TEXT("shell material fades too"), MID && MID->GetScalarParameterValue(FName(TEXT("Opacity")), MatOpacity) && FMath::IsNearlyEqual(MatOpacity, Opacity, 0.01f));
	}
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

	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, ThrowTestEye, false);
	AFoodThrowPrompt* Prompt = Throw->GetPrompt();
	if (!TestNotNull(TEXT("prompt spawned"), Prompt)) return false;
	TestTrue(TEXT("egg + gazing customer: prompt shown"), Prompt->IsShowing());
	TestEqual(TEXT("desktop text"), Prompt->GetShownText().ToString(), Config->PromptDesktop.ToString());
	TestTrue(TEXT("prompt next to the head"), FVector::Dist(Prompt->GetActorLocation(), Customer->HeadHitBox->GetComponentLocation()) < 60.f);
	const FVector ToEye = (ThrowTestEye - Prompt->GetActorLocation()).GetSafeNormal();
	TestTrue(TEXT("prompt faces the player"), FVector::DotProduct(Prompt->GetActorForwardVector(), ToEye) > 0.9f);

	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, ThrowTestEye, true);
	TestEqual(TEXT("VR text"), Prompt->GetShownText().ToString(), Config->PromptVR.ToString());
	{
		APawn* Barista = SpawnPlayer(W, { E::Coffee });
		Throw->UpdatePromptFrom(Barista, nullptr, Customer, ThrowTestEye, true);
		TestEqual(TEXT("coffee: VR splash text"), Prompt->GetShownText().ToString(), Config->PromptSplashVR.ToString());
		Throw->UpdatePromptFrom(Barista, nullptr, Customer, ThrowTestEye, false);
		TestEqual(TEXT("coffee: desktop splash text"), Prompt->GetShownText().ToString(), Config->PromptSplashDesktop.ToString());
	}

	// 換成做好的菜：同一幀就藏起來
	Pawn->FindComponentByClass<URestaurantInventoryComponent>()->SetSelectedSlot(1);
	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, ThrowTestEye, true);
	TestFalse(TEXT("dish selected: hidden"), Prompt->IsShowing());
	Pawn->FindComponentByClass<URestaurantInventoryComponent>()->SetSelectedSlot(0);

	Throw->UpdatePromptFrom(Pawn, nullptr, nullptr, ThrowTestEye, true);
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
	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, ThrowTestEye, true);
	TestFalse(TEXT("cooldown: hidden"), Prompt->IsShowing());

	// 客人被打倒
	Throw->Tick(1.f);
	Knock(Customer);
	Throw->UpdatePromptFrom(Pawn, nullptr, Customer, ThrowTestEye, true);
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

	TestEqual(TEXT("coffee: target"), Throw->GetThrowTargetFrom(Pawn, nullptr, Customer, ThrowTestEye), Customer);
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
	APawn* Second = SpawnPlayer(W, { E::Rice });
	AThrownFood* Egg = Throw->ThrowAt(Second, Customer);
	if (!TestNotNull(TEXT("second throw"), Egg)) return false;
	FThrowTestWorld::TickActor(Egg, 0.6f, 12);
	TestTrue(TEXT("two hits knock out"), Customer->IsDead());
	Throw->Tick(1.f);
	TestNull(TEXT("knocked out: no target"), Throw->GetThrowTargetFrom(SpawnPlayer(W, { E::Egg }), nullptr, Customer, ThrowTestEye));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowDesktopKeyTest, "Restaurant.Neil.FoodThrow.DesktopKey", NEIL_FT_FLAGS)
bool FNeilFoodThrowDesktopKeyTest::RunTest(const FString& Parameters)
{
	// alex 的 IA_Restaurant_Throw 還沒加之前用 F（電腦、頭盔都可以）；加好之後就不用 F，免得一按丟兩個
	TestTrue(TEXT("desktop, no throw action: F"), UFoodThrowSubsystem::UsesDesktopKey(false, false));
	TestFalse(TEXT("desktop, throw action bound: no F"), UFoodThrowSubsystem::UsesDesktopKey(true, false));
	// 戴頭盔也能按 F：左扳機沒人實測過，報告時萬一沒反應，旁邊的人按鍵盤 F 一樣能砸
	TestTrue(TEXT("VR, no throw action: F as a backup"), UFoodThrowSubsystem::UsesDesktopKey(false, true));
	TestFalse(TEXT("VR, throw action bound: no F"), UFoodThrowSubsystem::UsesDesktopKey(true, true));
	TestEqual(TEXT("the key is F"), UFoodThrowSubsystem::DesktopKey, EKeys::F);
	// 提示：能按的時候才顯示
	TestTrue(TEXT("prompt: desktop F"), UFoodThrowSubsystem::CanPromptThrow(false, false));
	TestTrue(TEXT("prompt: bound action"), UFoodThrowSubsystem::CanPromptThrow(true, true));
	TestTrue(TEXT("prompt: VR reads the left trigger itself"), UFoodThrowSubsystem::CanPromptThrow(false, true));

	// 戴頭盔、alex 的按鍵還沒加：自己讀左扳機。模板的 IMC_Weapon_Left 已經把左扳機綁給 OpenXR（預設就載入），所以按鍵訊號會進來
	TestTrue(TEXT("VR, no throw action: read the left trigger"), UFoodThrowSubsystem::UsesVRTriggerKeys(false, true));
	TestFalse(TEXT("VR, throw action bound: the action does it"), UFoodThrowSubsystem::UsesVRTriggerKeys(true, true));
	TestFalse(TEXT("desktop: no left trigger"), UFoodThrowSubsystem::UsesVRTriggerKeys(false, false));
	const TArray<FKey>& Keys = UFoodThrowSubsystem::GetVRTriggerKeys();
	for (const TCHAR* Name : { TEXT("Vive_Left_Trigger_Click"), TEXT("ValveIndex_Left_Trigger_Click"), TEXT("OculusTouch_Left_Trigger_Click") })
	{
		TestTrue(FString::Printf(TEXT("left trigger key %s"), Name), Keys.Contains(FKey(Name)) && FKey(Name).IsValid());
	}
	for (const FKey& Key : Keys)
	{
		TestFalse(*FString::Printf(TEXT("no right-hand key (%s)"), *Key.ToString()), Key.ToString().Contains(TEXT("Right")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowKeyPressTest, "Restaurant.Neil.FoodThrow.KeyPress", NEIL_FT_FLAGS)
bool FNeilFoodThrowKeyPressTest::RunTest(const FString& Parameters)
{
	// 真的按鍵事件走一遍：玩家控制器收到 F → 子系統的 Tick 讀到「剛按下」→ 丟出去。
	// 左扳機走同一段程式（只是按鍵不同），測不到的只有頭盔會不會把左扳機送進來
	FThrowTestWorld W;
	UFoodThrowSubsystem* Throw = W.World->GetSubsystem<UFoodThrowSubsystem>();
	APawn* Pawn = SpawnPlayer(W, { E::Egg });
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	if (!Throw || !Pawn || !Customer) return false;
	UCameraComponent* Camera = NewObject<UCameraComponent>(Pawn);
	Camera->SetupAttachment(Pawn->GetRootComponent());
	Camera->RegisterComponent();
	Camera->SetWorldLocationAndRotation(FVector(0.f, 0.f, Customer->GetActorLocation().Z), FRotator::ZeroRotator); // 跟 Aim 測試一樣對著客人身體中心

	APlayerController* PC = W.World->SpawnActor<APlayerController>();
	if (!TestNotNull(TEXT("player controller"), PC)) return false;
	PC->Possess(Pawn);
	PC->InitInputSystem();
	if (!TestNotNull(TEXT("player input"), PC->PlayerInput.Get())) return false;
	TestEqual(TEXT("first player controller"), W.World->GetFirstPlayerController(), PC);
	TestEqual(TEXT("aimed at the customer"), Throw->FindAimedCustomer(Pawn), Customer);

	auto Press = [&](const FKey& Key, EInputEvent Event)
	{
		PC->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Key, Event, Event == IE_Pressed ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
		PC->PlayerTick(0.016f);
		Throw->Tick(0.016f);
	};
	Throw->Tick(0.016f);
	TestEqual(TEXT("nothing thrown before the key"), CountThrown(W.World), 0);
	Press(UFoodThrowSubsystem::DesktopKey, IE_Pressed);
	TestEqual(TEXT("F throws an egg"), CountThrown(W.World), 1);
	Press(UFoodThrowSubsystem::DesktopKey, IE_Released);
	Throw->Tick(0.2f);
	Press(UFoodThrowSubsystem::DesktopKey, IE_Pressed);
	TestEqual(TEXT("press F again: another egg"), CountThrown(W.World), 2);
	Press(UFoodThrowSubsystem::DesktopKey, IE_Released);
	Throw->Tick(0.2f);
	Press(EKeys::G, IE_Pressed);
	TestEqual(TEXT("another key does nothing"), CountThrown(W.World), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowAimTest, "Restaurant.Neil.FoodThrow.Aim", NEIL_FT_FLAGS)
bool FNeilFoodThrowAimTest::RunTest(const FString& Parameters)
{
	// 任何位置的客人都能丟（走路、排隊、吃飯中），不是只有凝視得到的「入座等餐」客人
	FThrowTestWorld W;
	ACustomer* Customer = SpawnCustomer(W, FVector(300.f, 0.f, 0.f));
	if (!Customer) return false;
	TestFalse(TEXT("this customer is not seated / waiting (gaze would ignore it)"), Customer->IsWaitingForFood());
	const float R = Customer->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector AimEye(0.f, 0.f, Customer->GetActorLocation().Z);
	const float Range = 1000.f;
	const float Radius = 15.f;

	TestEqual(TEXT("straight at the customer"), FFoodThrowRules::FindAimedCustomer(W.World, AimEye, FVector::ForwardVector, Range, Radius, nullptr), Customer);
	const FVector Near = AimEye + FVector(0.f, R + 8.f, 0.f);
	TestEqual(TEXT("just beside the customer still counts (moving targets)"), FFoodThrowRules::FindAimedCustomer(W.World, Near, FVector::ForwardVector, Range, Radius, nullptr), Customer);
	TestNull(TEXT("far beside: miss"), FFoodThrowRules::FindAimedCustomer(W.World, AimEye + FVector(0.f, R + 60.f, 0.f), FVector::ForwardVector, Range, Radius, nullptr));
	TestNull(TEXT("too far"), FFoodThrowRules::FindAimedCustomer(W.World, AimEye, FVector::ForwardVector, 200.f, Radius, nullptr));
	TestNull(TEXT("looking away"), FFoodThrowRules::FindAimedCustomer(W.World, AimEye, FVector::BackwardVector, Range, Radius, nullptr));

	// 中間有牆：丟不到
	AStaticMeshActor* Wall = W.World->SpawnActor<AStaticMeshActor>(FVector(150.f, 0.f, AimEye.Z), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("wall"), Wall)) return false;
	Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
	Wall->SetActorScale3D(FVector(0.1f, 3.f, 3.f));
	TestNull(TEXT("wall in between"), FFoodThrowRules::FindAimedCustomer(W.World, AimEye, FVector::ForwardVector, Range, Radius, nullptr));
	TestEqual(TEXT("ignored actor does not block"), FFoodThrowRules::FindAimedCustomer(W.World, AimEye, FVector::ForwardVector, Range, Radius, Wall), Customer);
	Wall->Destroy();

	Knock(Customer);
	TestNull(TEXT("knocked out: not a target"), FFoodThrowRules::FindAimedCustomer(W.World, AimEye, FVector::ForwardVector, Range, Radius, nullptr));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowSplatHeadTest, "Restaurant.Neil.FoodThrow.SplatFollowsHead", NEIL_FT_FLAGS)
bool FNeilFoodThrowSplatHeadTest::RunTest(const FString& Parameters)
{
	// 客人低頭、轉頭時，臉上的痕跡要跟著頭轉，不能留在身體正前方（會浮在臉外面）
	FThrowTestWorld W;
	ACustomer* Customer = SpawnCustomer(W, FVector(250.f, 0.f, 0.f));
	if (!Customer) return false;
	if (!TestTrue(TEXT("customer mesh has a head bone"), Customer->GetMesh()->DoesSocketExist(TEXT("head")))) return false;
	UFoodSplatComponent* Splat = UFoodSplatComponent::FindOrAdd(Customer);
	Splat->AddSplat(EFoodSplatKind::EggFace);
	Splat->TickComponent(0.01f, LEVELTICK_All, nullptr);
	UStaticMeshComponent* Part = Splat->GetSplatShell(0);
	if (!TestNotNull(TEXT("part"), Part)) return false;
	const FVector Dir0 = Part->GetForwardVector(); // 圖投影的方向
	TestTrue(TEXT("upright: splat is in front of the face"), (Dir0 | Customer->GetActorForwardVector()) > 0.9f);

	// 整個身體往前傾 40 度（跟低頭一樣，頭的骨頭轉了，客人本身的方向沒變）
	const FQuat Tilt(Customer->GetActorRightVector(), FMath::DegreesToRadians(40.f));
	Customer->GetMesh()->SetWorldRotation(Tilt * Customer->GetMesh()->GetComponentQuat());
	Splat->TickComponent(0.01f, LEVELTICK_All, nullptr);
	const FVector Dir1 = Part->GetForwardVector();
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dir0 | Dir1, -1.f, 1.f)));
	TestTrue(FString::Printf(TEXT("splat turned with the head (%.1f deg, want ~40)"), Angle), FMath::Abs(Angle - 40.f) < 5.f);
	TestTrue(TEXT("splat turned the same way as the head"), (Tilt.RotateVector(Dir0) | Dir1) > 0.99f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNeilFoodThrowSplatPictureTest, "Restaurant.Neil.FoodThrow.SplatPictures", NEIL_FT_FLAGS)
bool FNeilFoodThrowSplatPictureTest::RunTest(const FString& Parameters)
{
	// 每種食材的痕跡圖：形狀要對（蛋黃、往下流、飯粒散開、五根手指），每次畫出來都一樣
	using K = EFoodSplatKind;
	const int32 N = FFoodSplatTextures::Size;
	auto AlphaAt = [&](const TArray<FColor>& Px, float U, float V) { return Px[FMath::Clamp(int32(V * N), 0, N - 1) * N + FMath::Clamp(int32(U * N), 0, N - 1)].A; };
	auto Coverage = [&](const TArray<FColor>& Px, float V0, float V1)
	{
		int64 Sum = 0, Count = 0;
		for (int32 y = int32(V0 * N); y < int32(V1 * N); ++y)
			for (int32 x = 0; x < N; ++x) { Sum += Px[y * N + x].A; ++Count; }
		return Count ? float(Sum) / (255.f * Count) : 0.f;
	};
	auto LowestRow = [&](const TArray<FColor>& Px)
	{
		for (int32 y = N - 1; y >= 0; --y)
			for (int32 x = 0; x < N; ++x)
				if (Px[y * N + x].A > 128) return float(y) / N;
		return 0.f;
	};

	TMap<K, TArray<FColor>> All;
	for (const K Kind : { K::EggFace, K::RiceCoat, K::Handprint, K::SauceDrip, K::CoffeeSplash })
	{
		TArray<FColor>& Px = All.Add(Kind);
		FFoodSplatTextures::Paint(Kind, N, Px);
		const FString Name = FString::Printf(TEXT("kind %d"), (int32)Kind);
		if (!TestEqual(*(Name + TEXT(": size")), Px.Num(), N * N)) continue;
		const float Cov = Coverage(Px, 0.f, 1.f);
		TestTrue(FString::Printf(TEXT("%s: covers part of the picture (%.2f)"), *Name, Cov), Cov > 0.08f && Cov < 0.7f);
		TestTrue(*(Name + TEXT(": edges of the picture are empty (no square border on the face)")),
			AlphaAt(Px, 0.f, 0.f) == 0 && AlphaAt(Px, 0.999f, 0.f) == 0 && AlphaAt(Px, 0.f, 0.999f) == 0 && AlphaAt(Px, 0.999f, 0.999f) == 0);
		{
			// 存一份 PNG 到 Saved/FoodSplat/ 方便看（Saved 不進 git）
			TArray64<uint8> Png;
			FImageUtils::PNGCompressImageArray(N, N, TArrayView64<const FColor>(Px.GetData(), Px.Num()), Png);
			FFileHelper::SaveArrayToFile(Png, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("FoodSplat"), FString::Printf(TEXT("splat_%d.png"), (int32)Kind)));
		}
		TArray<FColor> Again;
		FFoodSplatTextures::Paint(Kind, N, Again);
		TestTrue(*(Name + TEXT(": same picture every time")), Again == Px);
		const UTexture2D* Tex = FFoodSplatTextures::Get(Kind);
		TestTrue(*(Name + TEXT(": texture")), Tex && Tex->GetSizeX() == N && Tex->GetSizeY() == N && !Tex->SRGB); // 線性貼圖（見 FFoodSplatTextures::Get）
		TestTrue(*(Name + TEXT(": texture is shared")), FFoodSplatTextures::Get(Kind) == Tex);
		// 貼圖裡存的要是線性顏色（材質用 Linear Color 讀，不會再轉一次），不然顏色會被提亮兩次、變得很淡
		if (Tex && Tex->GetPlatformData() && Tex->GetPlatformData()->Mips.Num() > 0)
		{
			FTexture2DMipMap& Mip = const_cast<UTexture2D*>(Tex)->GetPlatformData()->Mips[0];
			const FColor* Stored = static_cast<const FColor*>(Mip.BulkData.LockReadOnly());
			int32 Wrong = 0, Checked = 0;
			for (int32 i = 0; Stored && i < Px.Num(); i += 97)
			{
				if (Px[i].A < 200) continue;
				FColor Want = FLinearColor::FromSRGBColor(Px[i]).ToFColor(false);
				++Checked;
				Wrong += (FMath::Abs(int32(Stored[i].R) - Want.R) > 3 || FMath::Abs(int32(Stored[i].G) - Want.G) > 3 || FMath::Abs(int32(Stored[i].B) - Want.B) > 3) ? 1 : 0;
			}
			Mip.BulkData.Unlock();
			TestTrue(FString::Printf(TEXT("%s: texture holds linear colours (%d of %d wrong; sample %s)"), *Name, Wrong, Checked,
				Stored ? TEXT("") : TEXT("no data")), Checked > 0 && Wrong == 0);
		}
		else
		{
			AddError(Name + TEXT(": texture has no CPU copy to check"));
		}
	}
	TestTrue(TEXT("each food looks different"), All[K::EggFace] != All[K::SauceDrip] && All[K::SauceDrip] != All[K::CoffeeSplash] && All[K::RiceCoat] != All[K::Handprint]);

	// 蛋：中間有一顆黃色的蛋黃，蛋白有往下流
	{
		const FColor C = All[K::EggFace][int32(0.46f * N) * N + int32(0.52f * N)];
		TestTrue(TEXT("egg: yolk in the middle is yellow"), C.R > 200 && C.G > 120 && C.G < 220 && C.B < 90 && C.A > 200);
		TestTrue(TEXT("egg: runs down"), LowestRow(All[K::EggFace]) > 0.85f);
		// 蛋白是透明的液體：大部分看得到底下的臉，只有亮光和反光點是白的
		TArray<uint8> WhiteAlpha;
		int32 Glints = 0;
		for (const FColor& P : All[K::EggFace])
		{
			if (P.A > 0 && P.B > 150 && P.R > 150 && P.G > 150) // 白色系（不是蛋黃、不是蛋殼的邊）
			{
				WhiteAlpha.Add(P.A);
				Glints += (P.A > 200 && P.R > 235 && P.G > 235 && P.B > 235) ? 1 : 0;
			}
		}
		WhiteAlpha.Sort();
		const int32 Median = WhiteAlpha.Num() ? WhiteAlpha[WhiteAlpha.Num() / 2] : 255;
		TestTrue(FString::Printf(TEXT("egg: white is see-through (median alpha %d)"), Median), WhiteAlpha.Num() > 2000 && Median < 90);
		TestTrue(FString::Printf(TEXT("egg: white has glossy glints (%d px)"), Glints), Glints > 40 && Glints < WhiteAlpha.Num() / 4);
	}
	// 醬：從上面一大坨往下流好幾條
	TestTrue(TEXT("sauce: heavier at the top"), Coverage(All[K::SauceDrip], 0.f, 0.4f) > Coverage(All[K::SauceDrip], 0.6f, 1.f) * 1.5f);
	TestTrue(TEXT("sauce: drips reach far down"), LowestRow(All[K::SauceDrip]) > 0.88f);
	{
		int32 Runs = 0;
		bool bIn = false;
		const int32 y = int32(0.72f * N);
		for (int32 x = 0; x < N; ++x)
		{
			const bool bNow = All[K::SauceDrip][y * N + x].A > 128;
			Runs += (bNow && !bIn) ? 1 : 0;
			bIn = bNow;
		}
		TestTrue(FString::Printf(TEXT("sauce: several separate drips (%d)"), Runs), Runs >= 3);
	}
	// 咖啡：潑開來，旁邊有噴出去的小點，也有往下滴
	{
		int32 Specks = 0;
		const TArray<FColor>& Px = All[K::CoffeeSplash];
		for (int32 y = 0; y < N; ++y)
			for (int32 x = 0; x < N; ++x)
			{
				const float Du = (x + 0.5f) / N - 0.5f, Dv = (y + 0.5f) / N - 0.5f;
				Specks += (Px[y * N + x].A > 128 && FMath::Sqrt(Du * Du + Dv * Dv) > 0.38f) ? 1 : 0;
			}
		TestTrue(FString::Printf(TEXT("coffee: splashed specks far from the centre (%d px)"), Specks), Specks > 60);
		TestTrue(TEXT("coffee: drips down"), LowestRow(Px) > 0.85f);
		const FColor C = Px[int32(0.5f * N) * N + int32(0.5f * N)];
		TestTrue(TEXT("coffee: brown"), C.R > C.G && C.G > C.B && C.R < 200 && C.A > 150);
	}
	// 飯：一團飯，旁邊散著幾顆
	{
		int32 Far = 0;
		const TArray<FColor>& Px = All[K::RiceCoat];
		for (int32 y = 0; y < N; ++y)
			for (int32 x = 0; x < N; ++x)
			{
				const float Du = (x + 0.5f) / N - 0.5f, Dv = (y + 0.5f) / N - 0.5f;
				Far += (Px[y * N + x].A > 128 && FMath::Sqrt(Du * Du + Dv * Dv) > 0.3f) ? 1 : 0;
			}
		TestTrue(FString::Printf(TEXT("rice: scattered grains (%d px)"), Far), Far > 80);
		const FColor C = Px[int32(0.5f * N) * N + int32(0.5f * N)];
		TestTrue(TEXT("rice: white"), C.R > 200 && C.G > 200 && C.B > 180 && C.A > 200);
	}
	// 肉：手印，手指那一排切過去有 4 根手指
	{
		int32 Runs = 0;
		bool bIn = false;
		const int32 y = int32(0.3f * N);
		for (int32 x = 0; x < N; ++x)
		{
			const bool bNow = All[K::Handprint][y * N + x].A > 100;
			Runs += (bNow && !bIn) ? 1 : 0;
			bIn = bNow;
		}
		TestEqual(TEXT("handprint: four fingers"), Runs, 4);
	}
	// 顏色要夠深、夠飽和：座位區燈光很亮（頭髮都會被打成淺灰），淺色在臉上會被洗成一片淡橘
	{
		auto Mean = [](const TArray<FColor>& Px)
		{
			FVector Sum(0.f);
			int32 Num = 0;
			for (const FColor& C : Px)
			{
				if (C.A > 200) { Sum += FVector(C.R, C.G, C.B); ++Num; }
			}
			return Num ? Sum / Num : FVector(255.f);
		};
		const FVector Coffee = Mean(All[K::CoffeeSplash]), Sauce = Mean(All[K::SauceDrip]), Hand = Mean(All[K::Handprint]);
		TestTrue(FString::Printf(TEXT("coffee: dark brown (%s)"), *Coffee.ToString()), Coffee.X < 55.f && Coffee.X > Coffee.Y && Coffee.Y > Coffee.Z);
		TestTrue(FString::Printf(TEXT("sauce: deep red-brown (%s)"), *Sauce.ToString()), Sauce.X > Sauce.Y * 3.f && Sauce.X < 115.f && Sauce.X > 70.f);
		TestTrue(FString::Printf(TEXT("handprint: strong red (%s)"), *Hand.ToString()), Hand.X > 110.f && Hand.X < 160.f && Hand.Y < 30.f && Hand.Z < 30.f);
	}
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
