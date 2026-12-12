// kuoyc：看配方畫面（#31）和打人結局門檻（#31，achen 12/11）的自動化測試。
// 在 UE 裡：Tools → Session Frontend → Automation，搜尋「Restaurant.UI」執行。
// 建一個 GameMode 是 ARestaurantGameMode 的空測試世界（URestaurantHUDSubsystem 會自動生成配方畫面、結算畫面），
// 再放一個有相機的玩家，不需要打開任何地圖。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UI/RecipeViewActor.h"
#include "UI/ResultsActor.h"
#include "UI/RestaurantHUDSubsystem.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Systems/RestaurantLevelSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Tests/AutomationCommon.h"

namespace KuoycRecipeViewTests
{
	// 名稱都加 Kuoyc：Unity Build 會把別人的測試檔跟這個檔案合在一起編譯
	struct FKuoycRecipeTestWorld
	{
		FTestWorldWrapper Wrapper;
		UWorld* World = nullptr;
		APawn* Pawn = nullptr;

		FKuoycRecipeTestWorld()
		{
			Wrapper.CreateTestWorld(EWorldType::Game);
			World = Wrapper.GetTestWorld();
			World->GetWorldSettings()->DefaultGameMode = ARestaurantGameMode::StaticClass();
			Wrapper.BeginPlayInTestWorld();

			// 玩家：站在原點、眼睛高 170 cm、面向 +X。配方畫面、結算畫面會擺在它前面
			Pawn = World->SpawnActor<APawn>(APawn::StaticClass(), FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 170.f)));
			UCameraComponent* Camera = NewObject<UCameraComponent>(Pawn, TEXT("KuoycTestCamera"));
			Pawn->SetRootComponent(Camera);
			Camera->RegisterComponent();
			Camera->SetWorldLocationAndRotation(FVector(0.f, 0.f, 170.f), FRotator::ZeroRotator);

			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Controller->SetPawn(Pawn); // 只讓 GetPlayerPawn(0) 找得到，不走 Possess（測試世界沒有本機玩家）
		}

		~FKuoycRecipeTestWorld()
		{
			Wrapper.DestroyTestWorld(/*bForceGarbageCollect=*/false);
		}

		ARestaurantGameMode* GameMode() const { return ARestaurantGameMode::GetRestaurantGameMode(World); }
		URestaurantHUDSubsystem* HUD() const { return World->GetSubsystem<URestaurantHUDSubsystem>(); }
		URestaurantLevelSubsystem* Level() const { return World->GetSubsystem<URestaurantLevelSubsystem>(); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKuoycRecipeViewTest, "Restaurant.UI.RecipeView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FKuoycRecipeViewTest::RunTest(const FString& Parameters)
{
	KuoycRecipeViewTests::FKuoycRecipeTestWorld W;
	ARestaurantGameMode* GameMode = W.GameMode();
	URestaurantHUDSubsystem* HUD = W.HUD();
	URestaurantLevelSubsystem* Level = W.Level();
	if (!TestNotNull(TEXT("GameMode is ARestaurantGameMode"), GameMode) || !TestNotNull(TEXT("HUD subsystem"), HUD)
		|| !TestNotNull(TEXT("Level subsystem"), Level))
	{
		return false;
	}
	ARestaurantRecipeViewActor* View = HUD->GetRecipeView();
	ARestaurantResultsActor* Results = HUD->GetResults();
	if (!TestNotNull(TEXT("HUD spawned the recipe view"), View) || !TestNotNull(TEXT("HUD spawned the results screen"), Results))
	{
		return false;
	}
	URestaurantGazeButtonComponent* Close = View->GetCloseButton();
	if (!TestNotNull(TEXT("Recipe view has a close button"), Close))
	{
		return false;
	}

	Level->StartLevel();

	// 1. 一開始是收起來的，按鈕沒有碰撞（不會擋到遊戲中的凝視、光線）
	TestFalse(TEXT("Starts closed"), View->IsViewOpen());
	TestTrue(TEXT("Starts hidden"), View->IsHidden());
	TestEqual(TEXT("Closed: button has no collision"), Close->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	TestFalse(TEXT("Closed: button can't be gazed"), Close->bGazeEnabled);

	// 2. 按看配方鍵（alex 的 ToggleRecipe）→ 出現在玩家正前方 1.6 公尺，不會暫停
	GameMode->ToggleRecipe();
	TestTrue(TEXT("Toggle: GameMode says visible"), GameMode->IsRecipeVisible());
	TestTrue(TEXT("Toggle: view opens"), View->IsViewOpen());
	TestFalse(TEXT("Toggle: view shown"), View->IsHidden());
	TestFalse(TEXT("Toggle: game is not paused"), GameMode->IsRestaurantPaused());
	TestEqual(TEXT("Open: button can be hit"), Close->GetCollisionEnabled(), ECollisionEnabled::QueryOnly);
	TestTrue(TEXT("Open: button can be gazed"), Close->bGazeEnabled);
	const FVector Location = View->GetActorLocation();
	TestTrue(FString::Printf(TEXT("Open: 160 cm in front of the eyes (X = %.1f)"), Location.X), FMath::IsNearlyEqual(Location.X, 160.f, 1.f));
	TestTrue(FString::Printf(TEXT("Open: centered left/right (Y = %.1f)"), Location.Y), FMath::IsNearlyEqual(Location.Y, 0.f, 1.f));
	TestTrue(FString::Printf(TEXT("Open: a little below eye height (Z = %.1f)"), Location.Z), Location.Z < 170.f && Location.Z > 140.f);
	TestTrue(TEXT("Open: faces the player"), View->GetActorForwardVector().Equals(FVector(-1.f, 0.f, 0.f), 0.01f));
	TestTrue(TEXT("Open: close button is below the eyes"), Close->GetComponentLocation().Z < 170.f);

	// 3. 再按一次 → 收起
	GameMode->ToggleRecipe();
	TestFalse(TEXT("Toggle again: GameMode says hidden"), GameMode->IsRecipeVisible());
	TestFalse(TEXT("Toggle again: view closes"), View->IsViewOpen());
	TestEqual(TEXT("Toggle again: button collision off"), Close->GetCollisionEnabled(), ECollisionEnabled::NoCollision);

	// 4. 「關閉」按鈕（凝視看滿或光線＋扳機）→ 收起，GameMode 的狀態也關掉（下一次按鍵才會是打開）
	GameMode->ToggleRecipe();
	TestTrue(TEXT("Reopen"), View->IsViewOpen());
	IRestaurantGazeTarget::Execute_OnGazeTriggered(Close, W.Pawn);
	TestFalse(TEXT("Close button: view closes"), View->IsViewOpen());
	TestFalse(TEXT("Close button: GameMode says hidden"), GameMode->IsRecipeVisible());
	GameMode->ToggleRecipe();
	TestTrue(TEXT("After close button, one press opens again"), View->IsViewOpen());

	// 4b. 開著配方邊走邊做菜：看得到就不動；走遠或轉身超過 RecenterDelay 秒 → 重新擺到面前
	View->Tick(View->RecenterDelay + 0.5f);
	TestTrue(FString::Printf(TEXT("Recenter: stays put while in view (X = %.1f)"), View->GetActorLocation().X), FMath::IsNearlyEqual(View->GetActorLocation().X, 160.f, 1.f));
	W.Pawn->SetActorLocation(FVector(-300.f, 0.f, 170.f)); // 往後退 3 公尺：還在正前方，但離 460 cm
	View->Tick(View->RecenterDelay + 0.5f);
	TestTrue(FString::Printf(TEXT("Recenter: follows when the player backs away (X = %.1f)"), View->GetActorLocation().X), FMath::IsNearlyEqual(View->GetActorLocation().X, -140.f, 1.f));
	W.Pawn->SetActorRotation(FRotator(0.f, 180.f, 0.f)); // 轉身
	View->Tick(View->RecenterDelay * 0.5f);
	TestTrue(TEXT("Recenter: waits RecenterDelay after turning"), FMath::IsNearlyEqual(View->GetActorLocation().X, -140.f, 1.f));
	View->Tick(View->RecenterDelay * 0.5f + 0.1f);
	TestTrue(FString::Printf(TEXT("Recenter: moves in front after turning (X = %.1f)"), View->GetActorLocation().X), FMath::IsNearlyEqual(View->GetActorLocation().X, -460.f, 1.f));
	TestTrue(TEXT("Recenter: faces the player after turning"), View->GetActorForwardVector().Equals(FVector(1.f, 0.f, 0.f), 0.01f));
	W.Pawn->SetActorLocationAndRotation(FVector(0.f, 0.f, 170.f), FRotator::ZeroRotator);

	// 5. 開著時關卡結束（服務滿人數提早過關，GameMode 不知道）→ 配方收起、結算畫面出現
	Level->ClearServedCount = 1;
	Level->ReportCustomerServed();
	TestEqual(TEXT("Level cleared"), Level->GetLevelState(), ERestaurantLevelState::Cleared);
	TestTrue(TEXT("Level end: results shown"), Results->IsResultsOpen());
	TestFalse(TEXT("Level end: view closes"), View->IsViewOpen());
	TestFalse(TEXT("Level end: GameMode says hidden"), GameMode->IsRecipeVisible());

	// 6. 結束後按看配方鍵：不打開，下一幀把 GameMode 的狀態關回去
	GameMode->ToggleRecipe();
	TestFalse(TEXT("After level end: view stays closed"), View->IsViewOpen());
	View->Tick(0.f);
	TestFalse(TEXT("After level end: GameMode back to hidden next tick"), GameMode->IsRecipeVisible());
	TestFalse(TEXT("After level end: still closed"), View->IsViewOpen());
	TestTrue(TEXT("After level end: results still shown"), Results->IsResultsOpen());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKuoycEndingThresholdTest, "Restaurant.UI.EndingThresholds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FKuoycEndingThresholdTest::RunTest(const FString& Parameters)
{
	// achen 12/11（#31）：5／12／20
	const ARestaurantResultsActor* Results = GetDefault<ARestaurantResultsActor>();
	TestEqual(TEXT("Villain threshold"), Results->VillainKills, 5);
	TestEqual(TEXT("Police threshold"), Results->PoliceKills, 12);
	TestEqual(TEXT("Legend threshold"), Results->LegendKills, 20);

	struct FCase { int32 Killed; ERestaurantEnding Expected; };
	const FCase Cases[] = {
		{ 0, ERestaurantEnding::Cleared }, { 4, ERestaurantEnding::Cleared },
		{ 5, ERestaurantEnding::Villain }, { 11, ERestaurantEnding::Villain },
		{ 12, ERestaurantEnding::Police }, { 19, ERestaurantEnding::Police },
		{ 20, ERestaurantEnding::Legend }, { 40, ERestaurantEnding::Legend },
	};
	for (const FCase& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("Cleared with %d killed"), Case.Killed), Results->ComputeEnding(true, Case.Killed), Case.Expected);
	}
	TestEqual(TEXT("Failed ignores kills"), Results->ComputeEnding(false, 30), ERestaurantEnding::Failed);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
