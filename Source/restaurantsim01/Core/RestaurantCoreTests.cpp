// 共用 C++ 的自動測試（組長維護）。
// 在 UE 裡：Tools → Session Frontend → Automation，搜尋「Restaurant.Alex」，勾起來按 Start Tests。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Tests/AutomationCommon.h"
#include "Core/RestaurantGameMode.h"

namespace AlexCoreTests
{
	// 空的測試世界，GameMode 用 C++ 的 ARestaurantGameMode（沒有玩家，所以不能測暫停）
	struct FAlexTestWorld
	{
		FTestWorldWrapper Wrapper;
		UWorld* World = nullptr;

		FAlexTestWorld()
		{
			Wrapper.CreateTestWorld(EWorldType::Game);
			World = Wrapper.GetTestWorld();
			World->GetWorldSettings()->DefaultGameMode = ARestaurantGameMode::StaticClass();
			Wrapper.BeginPlayInTestWorld();
		}

		~FAlexTestWorld()
		{
			Wrapper.DestroyTestWorld(/*bForceGarbageCollect=*/false);
		}

		ARestaurantGameMode* GameMode() const { return ARestaurantGameMode::GetRestaurantGameMode(World); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestRecipeToggle, "Restaurant.Alex.Recipe.Toggle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestRecipeToggle::RunTest(const FString& Parameters)
{
	AlexCoreTests::FAlexTestWorld W;
	ARestaurantGameMode* GameMode = W.GameMode();
	if (!TestNotNull(TEXT("測試世界有 ARestaurantGameMode"), GameMode))
	{
		return false;
	}

	TestFalse(TEXT("一開始配方畫面是關的"), GameMode->IsRecipeVisible());

	GameMode->ToggleRecipe();
	TestTrue(TEXT("按一次打開"), GameMode->IsRecipeVisible());
	GameMode->ToggleRecipe();
	TestFalse(TEXT("再按一次關閉"), GameMode->IsRecipeVisible());

	TestTrue(TEXT("SetRecipeVisible(true) 成功"), GameMode->SetRecipeVisible(true));
	TestTrue(TEXT("已經開著再開一次也算成功"), GameMode->SetRecipeVisible(true));

	// 評分扣到 0：配方畫面自動關掉，之後打不開
	GameMode->AddRating(-GameMode->GetRating());
	TestTrue(TEXT("評分 0 → 遊戲結束"), GameMode->IsGameOver());
	TestFalse(TEXT("遊戲結束時自動關閉配方畫面"), GameMode->IsRecipeVisible());
	TestFalse(TEXT("遊戲結束後打不開"), GameMode->SetRecipeVisible(true));
	GameMode->ToggleRecipe();
	TestFalse(TEXT("遊戲結束後按看配方鍵也打不開"), GameMode->IsRecipeVisible());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
