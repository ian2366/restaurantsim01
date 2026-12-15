// kuoyc：配方卡（#31）、左手旁邊的面板位置（#59）、VR 物品欄在視線下方（#60）、物品欄顯示內容（#31）和打人結局門檻（#31，achen 12/11）的自動化測試。
// 在 UE 裡：Tools → Session Frontend → Automation，搜尋「Restaurant.UI」執行。
// 建一個 GameMode 是 ARestaurantGameMode 的空測試世界（URestaurantHUDSubsystem 會自動生成配方畫面、結算畫面），
// 再放一個有相機的玩家，不需要打開任何地圖。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UI/RecipeViewActor.h"
#include "UI/ResultsActor.h"
#include "UI/RestaurantHUDActor.h"
#include "UI/RestaurantHUDSubsystem.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Interaction/NeilItemVisuals.h"
#include "Systems/RestaurantLevelSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "MotionControllerComponent.h"
#include "Tests/AutomationCommon.h"

namespace KuoycRecipeViewTests
{
	// 名稱都加 Kuoyc：Unity Build 會把別人的測試檔跟這個檔案合在一起編譯
	struct FKuoycRecipeTestWorld
	{
		FTestWorldWrapper Wrapper;
		UWorld* World = nullptr;
		APawn* Pawn = nullptr;
		UCameraComponent* Camera = nullptr;

		FKuoycRecipeTestWorld()
		{
			Wrapper.CreateTestWorld(EWorldType::Game);
			World = Wrapper.GetTestWorld();
			World->GetWorldSettings()->DefaultGameMode = ARestaurantGameMode::StaticClass();
			Wrapper.BeginPlayInTestWorld();

			// 玩家：站在原點、眼睛高 170 cm、面向 +X。結算畫面會擺在它前面
			Pawn = World->SpawnActor<APawn>(APawn::StaticClass(), FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 170.f)));
			Camera = NewObject<UCameraComponent>(Pawn, TEXT("KuoycTestCamera"));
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
	Level->StartLevel();

	// 1. 一開始是收起來的
	TestFalse(TEXT("Starts closed"), View->IsViewOpen());
	TestTrue(TEXT("Starts hidden"), View->IsHidden());

	// 2. 按看配方鍵（alex 的 ToggleRecipe）→ 沒有頭盔：出現在畫面左下角，不會暫停、沒有碰撞
	GameMode->ToggleRecipe();
	TestTrue(TEXT("Toggle: GameMode says visible"), GameMode->IsRecipeVisible());
	TestTrue(TEXT("Toggle: view opens"), View->IsViewOpen());
	TestFalse(TEXT("Toggle: view shown"), View->IsHidden());
	TestFalse(TEXT("Toggle: game is not paused"), GameMode->IsRestaurantPaused());
	TestFalse(TEXT("Desktop: not on the hand"), View->IsCardOnHand());
	TestFalse(TEXT("Open: no collision"), View->GetPanel()->IsCollisionEnabled());
	const FVector Location = View->GetPanel()->GetComponentLocation();
	TestTrue(FString::Printf(TEXT("Desktop: lower left of the view (%s)"), *Location.ToCompactString()),
		Location.X > 100.f && Location.Y < -50.f && Location.Z < 150.f);
	TestTrue(TEXT("Desktop: faces the player"), View->GetPanel()->GetForwardVector().Equals(FVector(-1.f, 0.f, 0.f), 0.01f));

	// 2b. 玩家轉身：卡片跟著畫面走
	W.Pawn->SetActorRotation(FRotator(0.f, 180.f, 0.f));
	View->Tick(0.1f);
	TestTrue(TEXT("Desktop: follows the view"), View->GetPanel()->GetComponentLocation().X < -100.f);
	W.Pawn->SetActorRotation(FRotator::ZeroRotator);

	// 3. 再按一次 → 收起；再按 → 打開
	GameMode->ToggleRecipe();
	TestFalse(TEXT("Toggle again: GameMode says hidden"), GameMode->IsRecipeVisible());
	TestFalse(TEXT("Toggle again: view closes"), View->IsViewOpen());
	GameMode->ToggleRecipe();
	TestTrue(TEXT("Reopen"), View->IsViewOpen());

	// 4. VR 擺法：配方卡在左手上方（不管手把軸向怎麼轉）；物品欄在視線正下方，不跟著手（#59、#60）
	ARestaurantHUDActor* HUDActor = HUD->GetHUDActor();
	if (!TestNotNull(TEXT("HUD actor"), HUDActor))
	{
		return false;
	}
	UMotionControllerComponent* Hand = NewObject<UMotionControllerComponent>(W.Pawn, TEXT("MotionControllerLeftGrip"));
	Hand->MotionSource = TEXT("Left");
	Hand->SetupAttachment(W.Camera);
	Hand->RegisterComponent();
	const FVector HandLocation(45.f, -15.f, 140.f);
	HUDActor->bDebugForceHandPanels = true;
	for (const FRotator& Grip : { FRotator::ZeroRotator, FRotator(0.f, 0.f, 180.f), FRotator(90.f, 0.f, 0.f), FRotator(-60.f, 120.f, 45.f) })
	{
		Hand->SetWorldLocationAndRotation(HandLocation, Grip);
		HUDActor->Tick(0.f);
		View->Tick(0.f);
		const FVector Card = View->GetPanel()->GetComponentLocation() - HandLocation;
		const FVector Bar = HUDActor->GetInventoryPanel()->GetComponentLocation();
		const FString Context = FString::Printf(TEXT("grip %s: card %s, inventory %s"), *Grip.ToCompactString(), *Card.ToCompactString(), *Bar.ToCompactString());
		TestTrue(TEXT("VR: card on the hand, inventory below the view, ") + Context, View->IsCardOnHand() && HUDActor->IsInventoryBelowView());
		TestTrue(TEXT("VR: card above the hand, ") + Context, Card.Z > 12.f);
		TestTrue(TEXT("VR: inventory straight ahead and below the eyes, ") + Context, Bar.X > 50.f && FMath::Abs(Bar.Y) < 1.f && Bar.Z < 170.f - 30.f);
	}
	HUDActor->bDebugForceHandPanels = false;
	HUDActor->Tick(0.f);
	View->Tick(0.f);
	TestFalse(TEXT("Back to desktop: card"), View->IsCardOnHand());
	TestFalse(TEXT("Back to desktop: inventory"), HUDActor->IsInventoryBelowView());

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKuoycHandPanelPlacementTest, "Restaurant.UI.HandPanelPlacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FKuoycHandPanelPlacementTest::RunTest(const FString& Parameters)
{
	// 各種手的位置（含正下方、正側邊）、頭的方向（含歪頭）：面板都要面向眼睛、離手的距離固定、沒有 NaN（#59）
	const FVector Eye(0.f, 0.f, 170.f);
	for (const FRotator& Head : { FRotator::ZeroRotator, FRotator(-80.f, 0.f, 0.f), FRotator(0.f, 135.f, 0.f), FRotator(-30.f, 60.f, 40.f) })
	{
		const FRotationMatrix HeadMatrix(Head);
		const FVector HeadRight = HeadMatrix.GetUnitAxis(EAxis::Y);
		const FVector Flat(HeadRight.X, HeadRight.Y, 0.f);
		for (const FVector& Offset : { FVector(45.f, -15.f, -30.f), FVector(0.f, 0.f, -60.f), FVector(0.f, -50.f, 0.f), FVector(50.f, 0.f, 0.f) })
		{
			const FVector Hand = Eye + Offset;
			const FTransform Right = FRestaurantUIStyle::ComputeHandPanelTransform(Eye, HeadRight, Hand, 19.f, 0.f);
			const FTransform Up = FRestaurantUIStyle::ComputeHandPanelTransform(Eye, HeadRight, Hand, 0.f, 18.f);
			const FString Context = FString::Printf(TEXT("head %s, hand %s"), *Head.ToCompactString(), *Offset.ToCompactString());
			TestFalse(TEXT("No NaN, ") + Context, Right.ContainsNaN() || Up.ContainsNaN());
			TestTrue(TEXT("19 cm from the hand, ") + Context, FMath::IsNearlyEqual(FVector::Distance(Right.GetLocation(), Hand), 19.f, 0.1f));
			TestTrue(TEXT("18 cm from the hand, ") + Context, FMath::IsNearlyEqual(FVector::Distance(Up.GetLocation(), Hand), 18.f, 0.1f));
			TestTrue(TEXT("Faces the eyes, ") + Context, Right.GetUnitAxis(EAxis::X).Equals((Eye - Right.GetLocation()).GetSafeNormal(), 0.01f));
			TestTrue(TEXT("Never above when asked for right, ") + Context, FVector::DotProduct(Right.GetLocation() - Hand, Up.GetLocation() - Hand) < 1.f);
			if (FMath::Abs((Eye - Right.GetLocation()).GetSafeNormal().Z) < 0.75f)
			{
				TestTrue(TEXT("Not tilted, ") + Context, FMath::Abs(Right.GetUnitAxis(EAxis::Y).Z) < 0.01f && Right.GetUnitAxis(EAxis::Z).Z > 0.f);
			}
			const FVector Sight = Offset.GetSafeNormal();
			if (FMath::Abs(FVector::DotProduct(Sight, Flat.GetSafeNormal())) < 0.95f)
			{
				TestTrue(TEXT("On the viewer's right, ") + Context, FVector::DotProduct(Right.GetLocation() - Hand, Flat) > 0.f);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKuoycDisplayedItemTest, "Restaurant.UI.DisplayedItem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FKuoycDisplayedItemTest::RunTest(const FString& Parameters)
{
	// #31：右手拿的模型要等飛入動畫到了才換
	KuoycRecipeViewTests::FKuoycRecipeTestWorld W;
	ARestaurantHUDActor* HUDActor = W.HUD() ? W.HUD()->GetHUDActor() : nullptr;
	if (!TestNotNull(TEXT("HUD actor"), HUDActor))
	{
		return false;
	}
	ERestaurantItem Item = ERestaurantItem::Egg;
	TestFalse(TEXT("No inventory yet: returns false"), ARestaurantHUDActor::GetDisplayedItemAt(W.World, 0, Item));
	TestEqual(TEXT("No inventory yet: item is None"), Item, ERestaurantItem::None);

	URestaurantInventoryComponent* Inventory = NewObject<URestaurantInventoryComponent>(W.Pawn, TEXT("KuoycTestInventory"));
	Inventory->RegisterComponent();
	TestFalse(TEXT("Slots not built yet: returns false"), ARestaurantHUDActor::GetDisplayedItemAt(W.World, 0, Item));
	HUDActor->GetInventoryPanel()->GetUserWidgetObject()->TakeWidget(); // 沒有畫面的測試世界：自己建立格子
	HUDActor->Tick(0.f); // 綁定物品欄
	TArray<TPair<int32, ERestaurantItem>> Changes;
	HUDActor->OnDisplayedItemChanged.AddLambda([&Changes](int32 Slot, ERestaurantItem Changed) { Changes.Emplace(Slot, Changed); });

	// 冰箱的順序：先放進物品欄，同一幀才說會飛過來
	++GFrameCounter;
	Inventory->AddItem(ERestaurantItem::Meat);
	ARestaurantHUDActor::ExpectItemFlyout(W.World, ERestaurantItem::Meat, 4.f);
	HUDActor->Tick(0.1f);
	TestTrue(TEXT("Flying: query works"), ARestaurantHUDActor::GetDisplayedItemAt(W.World, 0, Item));
	TestEqual(TEXT("Flying: still empty"), Item, ERestaurantItem::None);
	TestEqual(TEXT("Flying: no event"), Changes.Num(), 0);

	ARestaurantHUDActor::NotifyItemFlyoutLanded(W.World, ERestaurantItem::Meat);
	HUDActor->Tick(0.1f);
	ARestaurantHUDActor::GetDisplayedItemAt(W.World, 0, Item);
	TestEqual(TEXT("Landed: meat"), Item, ERestaurantItem::Meat);
	if (TestEqual(TEXT("Landed: one event"), Changes.Num(), 1))
	{
		TestEqual(TEXT("Landed: event slot"), Changes[0].Key, 0);
		TestEqual(TEXT("Landed: event item"), Changes[0].Value, ERestaurantItem::Meat);
	}
	// #54：沒有模型的物品不會飛過來，不能等。編輯器裡每種物品都有模型，所以用一個不存在的代號代替
	const ERestaurantItem NoMesh = static_cast<ERestaurantItem>(200);
	TestNull(TEXT("No mesh: precondition"), UNeilItemVisuals::GetItemMesh(NoMesh));
	++GFrameCounter;
	Inventory->AddItem(NoMesh);
	ARestaurantHUDActor::ExpectItemFlyout(W.World, NoMesh, 8.f);
	TestTrue(TEXT("No mesh: query works"), ARestaurantHUDActor::GetDisplayedItemAt(W.World, 1, Item));
	TestTrue(TEXT("No mesh: shows right away"), Item == NoMesh);
	TestFalse(TEXT("Bad slot: returns false"), ARestaurantHUDActor::GetDisplayedItemAt(W.World, 99, Item));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKuoycInventoryBelowViewTest, "Restaurant.UI.InventoryBelowView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FKuoycInventoryBelowViewTest::RunTest(const FString& Parameters)
{
	// #60（ian 12/15 實測）：VR 物品欄在視線正下方，不跟著頭，只在身體轉過去時慢慢跟過來
	KuoycRecipeViewTests::FKuoycRecipeTestWorld W;
	ARestaurantHUDActor* HUDActor = W.HUD() ? W.HUD()->GetHUDActor() : nullptr;
	if (!TestNotNull(TEXT("HUD actor"), HUDActor))
	{
		return false;
	}
	UWidgetComponent* Panel = HUDActor->GetInventoryPanel();
	const float Distance = HUDActor->InventoryVRDistance;
	const float Down = FMath::DegreesToRadians(HUDActor->InventoryVRDownAngle);
	auto Expected = [&](const FVector& Eye, float Yaw)
	{
		return Eye + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(FMath::Cos(Down) * Distance, 0.f, -FMath::Sin(Down) * Distance));
	};
	auto TickFor = [&](float Seconds)
	{
		for (float T = 0.f; T < Seconds - KINDA_SMALL_NUMBER; T += 0.1f)
		{
			HUDActor->Tick(0.1f);
		}
	};

	// 1. 電腦測試模式：掛在相機前方
	HUDActor->Tick(0.f);
	TestFalse(TEXT("Desktop: not below the view"), HUDActor->IsInventoryBelowView());

	// 2. VR：正前方、往下 28°、面向眼睛、上緣水平，第 1 格在左邊
	const FVector Eye(0.f, 0.f, 170.f);
	HUDActor->bDebugForceHandPanels = true;
	HUDActor->Tick(0.f);
	TestTrue(TEXT("VR: below the view"), HUDActor->IsInventoryBelowView());
	const FVector Start = Panel->GetComponentLocation();
	TestTrue(FString::Printf(TEXT("VR: straight ahead, %.0f deg down (%s)"), HUDActor->InventoryVRDownAngle, *Start.ToCompactString()),
		Start.Equals(Expected(Eye, 0.f), 0.5f));
	TestTrue(TEXT("VR: faces the eyes"), Panel->GetForwardVector().Equals((Eye - Start).GetSafeNormal(), 0.01f));
	TestTrue(TEXT("VR: top edge level"), FMath::Abs(Panel->GetRightVector().Z) < 0.01f && Panel->GetUpVector().Z > 0.f);
	TestTrue(TEXT("VR: width"), FMath::IsNearlyEqual(Panel->GetComponentScale().X * Panel->GetDrawSize().X, HUDActor->InventoryVRWorldWidth, 0.1f));
	TestTrue(TEXT("VR: slot 1 on the left"), FVector::DotProduct(
		HUDActor->GetInventorySlotWorldLocation(4) - HUDActor->GetInventorySlotWorldLocation(0), FVector::RightVector) > 0.f);

	// 3. 低頭看它、抬頭、稍微轉頭（30°）、歪頭：完全不動
	for (const FRotator& Head : { FRotator(-40.f, 0.f, 0.f), FRotator(30.f, 0.f, 0.f), FRotator(0.f, 30.f, 0.f), FRotator(-20.f, -30.f, 15.f) })
	{
		W.Camera->SetWorldRotation(Head);
		TickFor(2.f);
		TestTrue(FString::Printf(TEXT("Head %s: stays put (%s)"), *Head.ToCompactString(), *Panel->GetComponentLocation().ToCompactString()),
			Panel->GetComponentLocation().Equals(Start, 0.5f));
	}

	// 4. 低頭看正下方，就算鏡頭的 Yaw 是 170°，也不會跟著轉
	W.Camera->SetWorldRotation(FRotator(-89.f, 170.f, 0.f));
	TickFor(2.f);
	TestTrue(TEXT("Looking straight down: stays put"), Panel->GetComponentLocation().Equals(Start, 0.5f));

	// 5. 身體轉 90°：慢慢跟過來，不是一下子跳過去；最後停在正前方
	W.Camera->SetWorldRotation(FRotator(0.f, 90.f, 0.f));
	HUDActor->Tick(0.1f);
	const float FirstStep = HUDActor->GetInventoryFollowYaw();
	TestTrue(FString::Printf(TEXT("Turn: starts following smoothly (yaw %.1f)"), FirstStep), FirstStep > 1.f && FirstStep < 60.f);
	TickFor(5.f);
	const float Settled = HUDActor->GetInventoryFollowYaw();
	TestTrue(FString::Printf(TEXT("Turn: catches up (yaw %.1f)"), Settled), FMath::Abs(FMath::FindDeltaAngleDegrees(Settled, 90.f)) < 3.f);
	TestTrue(TEXT("Turn: in front again"), Panel->GetComponentLocation().Equals(Expected(Eye, Settled), 0.5f));
	TestTrue(TEXT("Turn: slot 1 still on the left"), FVector::DotProduct(
		HUDActor->GetInventorySlotWorldLocation(4) - HUDActor->GetInventorySlotWorldLocation(0), W.Camera->GetRightVector()) > 0.f);

	// 6. 暫停中（Tick 的時間是 0）不會跟著轉
	W.Camera->SetWorldRotation(FRotator(0.f, -90.f, 0.f));
	HUDActor->Tick(0.f);
	TestTrue(TEXT("Zero delta: does not move"), FMath::IsNearlyEqual(HUDActor->GetInventoryFollowYaw(), Settled, 0.01f));

	// 7. 瞬移、蹲下：跟著眼睛的位置
	W.Camera->SetWorldRotation(FRotator(0.f, Settled, 0.f));
	const FVector NewEye(500.f, -200.f, 120.f);
	W.Pawn->SetActorLocation(NewEye);
	HUDActor->Tick(0.1f);
	TestTrue(TEXT("Teleport: follows the eyes"), Panel->GetComponentLocation().Equals(Expected(NewEye, HUDActor->GetInventoryFollowYaw()), 0.5f));

	// 8. 回到電腦測試模式：掛回相機前方
	HUDActor->bDebugForceHandPanels = false;
	HUDActor->Tick(0.f);
	TestFalse(TEXT("Back to desktop"), HUDActor->IsInventoryBelowView());
	const FVector Local = W.Camera->GetComponentTransform().InverseTransformPosition(Panel->GetComponentLocation());
	TestTrue(FString::Printf(TEXT("Back to desktop: desktop offset (%s)"), *Local.ToCompactString()), Local.Equals(HUDActor->InventoryDesktopOffset, 0.5f));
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
