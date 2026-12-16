// 共用 C++ 的自動測試（組長維護）。
// 在 UE 裡：Tools → Session Frontend → Automation，搜尋「Restaurant.Alex」，勾起來按 Start Tests。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Tests/AutomationCommon.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "EnhancedInputDeveloperSettings.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Core/RestaurantHandGrabComponent.h"
#include "Core/RestaurantHeldItemComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantPlayerInputComponent.h"
#include "Core/RestaurantPunchComponent.h"
#include "GameFramework/Pawn.h"
#include "Interaction/GlowGazeButtonComponent.h"
#include "Systems/ItemStorageSlot.h"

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

// #19：OpenXR 只認 Default Mapping Contexts 裡的 IMC。檢查 Vive 手把每個按鍵都有設定、沒有重複，模板的 IMC_Default 沒有回來
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestViveInputMapping, "Restaurant.Alex.Input.ViveMapping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestViveInputMapping::RunTest(const FString& Parameters)
{
	const URestaurantPlayerInputComponent* Defaults = GetDefault<URestaurantPlayerInputComponent>();
	UInputMappingContext* Restaurant = Defaults->MappingContextAsset.LoadSynchronous();
	UInputMappingContext* Movement = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Core/Input/IMC_RestaurantVR.IMC_RestaurantVR"));
	if (!TestNotNull(TEXT("IMC_Restaurant 載入成功"), Restaurant) || !TestNotNull(TEXT("IMC_RestaurantVR 載入成功"), Movement))
	{
		return false;
	}

	// 1. 兩個 IMC 都在 Default Mapping Contexts，模板的 IMC_Default 不在（不然 Menu 鍵會開模板選單、觸控板一碰就瞬移）
	bool bHasRestaurant = false, bHasMovement = false, bHasTemplateDefault = false;
	for (const FDefaultContextSetting& Setting : GetDefault<UEnhancedInputDeveloperSettings>()->DefaultMappingContexts)
	{
		const FString Path = Setting.InputMappingContext.ToSoftObjectPath().ToString();
		bHasRestaurant |= Path == TEXT("/Game/Core/Input/IMC_Restaurant.IMC_Restaurant");
		bHasMovement |= Path == TEXT("/Game/Core/Input/IMC_RestaurantVR.IMC_RestaurantVR");
		bHasTemplateDefault |= Path == TEXT("/Game/XRFramework/Input/IMC_Default.IMC_Default");
	}
	TestTrue(TEXT("IMC_Restaurant 在 Default Mapping Contexts"), bHasRestaurant);
	TestTrue(TEXT("IMC_RestaurantVR 在 Default Mapping Contexts"), bHasMovement);
	TestFalse(TEXT("模板 IMC_Default 不在 Default Mapping Contexts"), bHasTemplateDefault);

	// 2. 每個 Vive 按鍵對到正確的動作，而且只出現一次
	TMap<FName, FString> ViveKeyToAction;
	auto Collect = [this, &ViveKeyToAction](const UInputMappingContext* Context)
	{
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			const FName Key = Mapping.Key.GetFName();
			if (!Mapping.Action || !Key.ToString().StartsWith(TEXT("Vive_")))
			{
				continue;
			}
			TestFalse(FString::Printf(TEXT("%s 只設定一次"), *Key.ToString()), ViveKeyToAction.Contains(Key));
			ViveKeyToAction.Add(Key, Mapping.Action->GetName());
		}
	};
	Collect(Restaurant);
	Collect(Movement);

	const TPair<const TCHAR*, const TCHAR*> Expected[] = {
		{ TEXT("Vive_Right_Trigger_Click"), TEXT("IA_Restaurant_Interact") },
		{ TEXT("Vive_Right_Grip_Click"), TEXT("IA_Restaurant_NextSlot") },
		{ TEXT("Vive_Left_Grip_Click"), TEXT("IA_Restaurant_PreviousSlot") },
		{ TEXT("Vive_Left_Menu_Click"), TEXT("IA_Restaurant_Menu") },
		{ TEXT("Vive_Right_Menu_Click"), TEXT("IA_Restaurant_Recipe") },
		{ TEXT("Vive_Left_Trackpad_Click"), TEXT("IA_Restaurant_TurnPress") },
		{ TEXT("Vive_Left_Trackpad_X"), TEXT("IA_Restaurant_TurnAxis") },
		{ TEXT("Vive_Left_Trackpad_Y"), TEXT("IA_Restaurant_TrackpadY") },
		{ TEXT("Vive_Right_Trackpad_Click"), TEXT("IA_Move") },
	};
	for (const TPair<const TCHAR*, const TCHAR*>& Pair : Expected)
	{
		const FString* Action = ViveKeyToAction.Find(FName(Pair.Key));
		TestEqual(FString::Printf(TEXT("%s → %s"), Pair.Key, Pair.Value), Action ? *Action : FString(TEXT("(沒有設定)")), FString(Pair.Value));
	}
	TestFalse(TEXT("右觸控板只碰到不會瞬移（Vive_Right_Trackpad_Y 沒有設定）"), ViveKeyToAction.Contains(FName(TEXT("Vive_Right_Trackpad_Y"))));

	// 3. 暫停中：選單鍵、扳機要能用；看配方不行
	TestTrue(TEXT("選單鍵暫停中也觸發"), Defaults->MenuActionAsset.LoadSynchronous()->bTriggerWhenPaused);
	TestTrue(TEXT("扳機暫停中也觸發"), Defaults->InteractActionAsset.LoadSynchronous()->bTriggerWhenPaused);
	TestFalse(TEXT("看配方暫停中不觸發"), Defaults->RecipeActionAsset.LoadSynchronous()->bTriggerWhenPaused);

	// 4. 鍵盤（電腦測試模式）也在同一個 IMC
	TSet<FKey> Keys;
	for (const FEnhancedActionKeyMapping& Mapping : Restaurant->GetMappings())
	{
		Keys.Add(Mapping.Key);
	}
	for (const FKey& Key : { EKeys::E, EKeys::Tab, EKeys::Q, EKeys::M, EKeys::R })
	{
		TestTrue(FString::Printf(TEXT("鍵盤 %s 有設定"), *Key.ToString()), Keys.Contains(Key));
	}
	return true;
}

// #19：蘑菇頭＋ABXY 手把。Focus 3／Cosmos 有自己的按鍵（Plugins/RestaurantXRControllers），
// 執行環境不支援時用 OculusTouch_*／ValveIndex_* 對應過去，最後還有 SimpleController_*。每個按鍵對到正確的動作、只出現一次
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestThumbstickInputMapping, "Restaurant.Alex.Input.ThumbstickMapping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestThumbstickInputMapping::RunTest(const FString& Parameters)
{
	const URestaurantPlayerInputComponent* Defaults = GetDefault<URestaurantPlayerInputComponent>();
	UInputMappingContext* Restaurant = Defaults->MappingContextAsset.LoadSynchronous();
	UInputMappingContext* Movement = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/Core/Input/IMC_RestaurantVR.IMC_RestaurantVR"));
	if (!TestNotNull(TEXT("IMC_Restaurant 載入成功"), Restaurant) || !TestNotNull(TEXT("IMC_RestaurantVR 載入成功"), Movement))
	{
		return false;
	}
	// 一個軸一個 Axis1D：Axis2D 的 IA 在 OpenXR 會宣告成向量，綁不到 thumbstick/x、thumbstick/y，頭盔上會沒反應
	for (const TSoftObjectPtr<UInputAction>& Asset : { Defaults->MoveForwardActionAsset, Defaults->MoveRightActionAsset, Defaults->SlotStickActionAsset, Defaults->TrackpadYActionAsset })
	{
		const UInputAction* Action = Asset.LoadSynchronous();
		TestTrue(FString::Printf(TEXT("%s 是 Axis1D"), *Asset.GetAssetName()), Action && Action->ValueType == EInputActionValueType::Axis1D);
	}
	for (const TSoftObjectPtr<UInputAction>& Asset : { Defaults->TurnLeftActionAsset, Defaults->TurnRightActionAsset, Defaults->GrabActionAsset })
	{
		const UInputAction* Action = Asset.LoadSynchronous();
		TestTrue(FString::Printf(TEXT("%s 是 Boolean"), *Asset.GetAssetName()), Action && Action->ValueType == EInputActionValueType::Boolean);
	}

	TMap<FName, FString> KeyToAction;
	auto Collect = [this, &KeyToAction](const UInputMappingContext* Context)
	{
		for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappings())
		{
			const FName Key = Mapping.Key.GetFName();
			const FString KeyName = Key.ToString();
			if (!Mapping.Action || !(KeyName.StartsWith(TEXT("OculusTouch_")) || KeyName.StartsWith(TEXT("ValveIndex_"))
				|| KeyName.StartsWith(TEXT("ViveFocus3_")) || KeyName.StartsWith(TEXT("ViveCosmos_")) || KeyName.StartsWith(TEXT("SimpleController_"))))
			{
				continue;
			}
			TestFalse(FString::Printf(TEXT("%s 只設定一次"), *KeyName), KeyToAction.Contains(Key));
			TestTrue(FString::Printf(TEXT("%s 是有效的按鍵"), *KeyName), Mapping.Key.IsValid());
			KeyToAction.Add(Key, Mapping.Action->GetName());
		}
	};
	Collect(Restaurant);
	Collect(Movement);

	const TPair<const TCHAR*, const TCHAR*> Expected[] = {
		{ TEXT("OculusTouch_Right_Trigger_Click"), TEXT("IA_Restaurant_Interact") },
		{ TEXT("OculusTouch_Right_Grip_Axis"), TEXT("IA_Restaurant_Grab") },
		{ TEXT("OculusTouch_Left_Menu_Click"), TEXT("IA_Restaurant_Menu") },
		{ TEXT("OculusTouch_Right_B_Click"), TEXT("IA_Restaurant_Recipe") },
		{ TEXT("OculusTouch_Left_Thumbstick_X"), TEXT("IA_Restaurant_MoveRight") },
		{ TEXT("OculusTouch_Left_Thumbstick_Y"), TEXT("IA_Restaurant_MoveForward") },
		{ TEXT("OculusTouch_Right_Thumbstick_X"), TEXT("IA_Restaurant_SlotStick") },
		{ TEXT("OculusTouch_Left_X_Click"), TEXT("IA_Restaurant_TurnLeft") },
		{ TEXT("OculusTouch_Left_Y_Click"), TEXT("IA_Restaurant_TurnRight") },
		{ TEXT("OculusTouch_Right_Thumbstick_Y"), TEXT("IA_Move") },
		{ TEXT("ValveIndex_Right_Trigger_Click"), TEXT("IA_Restaurant_Interact") },
		{ TEXT("ValveIndex_Right_Grip_Axis"), TEXT("IA_Restaurant_Grab") },
		{ TEXT("ValveIndex_Left_B_Click"), TEXT("IA_Restaurant_Menu") },
		{ TEXT("ValveIndex_Right_B_Click"), TEXT("IA_Restaurant_Recipe") },
		{ TEXT("ValveIndex_Left_Thumbstick_X"), TEXT("IA_Restaurant_MoveRight") },
		{ TEXT("ValveIndex_Left_Thumbstick_Y"), TEXT("IA_Restaurant_MoveForward") },
		{ TEXT("ValveIndex_Right_Thumbstick_X"), TEXT("IA_Restaurant_SlotStick") },
		{ TEXT("ValveIndex_Left_A_Click"), TEXT("IA_Restaurant_TurnLeft") },
		{ TEXT("ValveIndex_Right_A_Click"), TEXT("IA_Restaurant_TurnRight") },
		{ TEXT("ValveIndex_Right_Thumbstick_Y"), TEXT("IA_Move") },
		{ TEXT("SimpleController_Right_Select_Click"), TEXT("IA_Restaurant_Interact") },
		{ TEXT("SimpleController_Left_Select_Click"), TEXT("IA_Restaurant_NextSlot") },
		{ TEXT("SimpleController_Left_Menu_Click"), TEXT("IA_Restaurant_Menu") },
	};
	for (const TCHAR* Prefix : { TEXT("ViveFocus3"), TEXT("ViveCosmos") })
	{
		const TPair<const TCHAR*, const TCHAR*> HTC[] = {
			{ TEXT("Right_Trigger_Click"), TEXT("IA_Restaurant_Interact") },
			{ TEXT("Right_Grip_Click"), TEXT("IA_Restaurant_Grab") },
			{ TEXT("Left_Menu_Click"), TEXT("IA_Restaurant_Menu") },
			{ TEXT("Right_B_Click"), TEXT("IA_Restaurant_Recipe") },
			{ TEXT("Left_Thumbstick_X"), TEXT("IA_Restaurant_MoveRight") },
			{ TEXT("Left_Thumbstick_Y"), TEXT("IA_Restaurant_MoveForward") },
			{ TEXT("Right_Thumbstick_X"), TEXT("IA_Restaurant_SlotStick") },
			{ TEXT("Left_X_Click"), TEXT("IA_Restaurant_TurnLeft") },
			{ TEXT("Left_Y_Click"), TEXT("IA_Restaurant_TurnRight") },
			{ TEXT("Right_Thumbstick_Y"), TEXT("IA_Move") },
		};
		for (const TPair<const TCHAR*, const TCHAR*>& Pair : HTC)
		{
			const FString Key = FString::Printf(TEXT("%s_%s"), Prefix, Pair.Key);
			const FString* Action = KeyToAction.Find(FName(*Key));
			TestEqual(FString::Printf(TEXT("%s → %s"), *Key, Pair.Value), Action ? *Action : FString(TEXT("(沒有設定)")), FString(Pair.Value));
		}
	}
	for (const TPair<const TCHAR*, const TCHAR*>& Pair : Expected)
	{
		const FString* Action = KeyToAction.Find(FName(Pair.Key));
		TestEqual(FString::Printf(TEXT("%s → %s"), Pair.Key, Pair.Value), Action ? *Action : FString(TEXT("(沒有設定)")), FString(Pair.Value));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestSlotStick, "Restaurant.Alex.Input.SlotStick",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestSlotStick::RunTest(const FString& Parameters)
{
	URestaurantPlayerInputComponent* Input = NewObject<URestaurantPlayerInputComponent>(GetTransientPackage());
	TestEqual(TEXT("輕推不換"), Input->UpdateSlotStick(0.5f), 0);
	TestEqual(TEXT("斜推 45 度（0.707）不換，留給瞬移"), Input->UpdateSlotStick(0.707f), 0);
	TestEqual(TEXT("推到右邊：下一格"), Input->UpdateSlotStick(0.9f), 1);
	TestEqual(TEXT("一直推著不會連續換"), Input->UpdateSlotStick(1.f), 0);
	TestEqual(TEXT("還沒回到中間不能再換"), Input->UpdateSlotStick(0.5f), 0);
	TestEqual(TEXT("回到中間"), Input->UpdateSlotStick(0.1f), 0);
	TestEqual(TEXT("推到左邊：上一格"), Input->UpdateSlotStick(-0.8f), -1);
	TestEqual(TEXT("直接從左甩到右也要先回中間"), Input->UpdateSlotStick(0.9f), 0);
	TestEqual(TEXT("放開"), Input->UpdateSlotStick(0.f), 0);
	TestEqual(TEXT("放開後可以再換"), Input->UpdateSlotStick(0.9f), 1);

	TestTrue(TEXT("初代 Vive：按觸控板上側＝走路"), Input->IsTrackpadMovePress(FVector2D(0.2f, 0.8f)));
	TestTrue(TEXT("初代 Vive：按觸控板下側＝走路"), Input->IsTrackpadMovePress(FVector2D(-0.2f, -0.8f)));
	TestFalse(TEXT("初代 Vive：按觸控板右側＝轉向，不走路"), Input->IsTrackpadMovePress(FVector2D(0.8f, 0.2f)));
	TestFalse(TEXT("初代 Vive：按中間不走路"), Input->IsTrackpadMovePress(FVector2D(0.f, 0.2f)));
	return true;
}

namespace AlexCoreTests
{
	// 擋路／被打用的方塊（引擎的 1m 方塊）
	AActor* SpawnBox(UWorld* World, TSubclassOf<AActor> Class, const FVector& Location, const FVector& Scale, ECollisionChannel Channel)
	{
		AActor* Box = World->SpawnActor<AActor>(Class);
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Box, TEXT("BoxMesh"));
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCollisionObjectType(Channel);
		Mesh->SetCollisionResponseToAllChannels(ECR_Block);
		Box->SetRootComponent(Mesh);
		Mesh->RegisterComponent();
		Box->SetActorLocation(Location);
		Box->SetActorScale3D(Scale);
		return Box;
	}
}

// #60：左蘑菇頭平滑移動（像 WASD，照頭看的方向，撞到東西會停）
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestSmoothMove, "Restaurant.Alex.Input.SmoothMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestSmoothMove::RunTest(const FString& Parameters)
{
	AlexCoreTests::FAlexTestWorld W;
	AActor* Player = W.World->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Player, TEXT("Root"));
	Player->SetRootComponent(Root);
	Root->RegisterComponent();
	UCameraComponent* Camera = NewObject<UCameraComponent>(Player, TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->RegisterComponent();
	Camera->SetRelativeLocation(FVector(50.f, 30.f, 170.f)); // VR 裡人不一定站在 Pawn 原點
	URestaurantPlayerInputComponent* Input = NewObject<URestaurantPlayerInputComponent>(Player); // 不註冊，只測移動

	auto MovedFrom = [&](const FVector& Start, FVector2D Stick, float Seconds)
	{
		Player->SetActorLocation(Start);
		Input->SmoothMove(Stick, Seconds);
		return Player->GetActorLocation() - Start;
	};

	const float Speed = Input->MoveSpeed;
	TestTrue(TEXT("沒推不動"), MovedFrom(FVector::ZeroVector, FVector2D(0.f, 0.f), 0.1f).IsZero());
	TestTrue(TEXT("死區內不動（飄移）"), MovedFrom(FVector::ZeroVector, FVector2D(0.1f, 0.1f), 0.1f).IsZero());
	TestTrue(TEXT("往前推到底：往前走 MoveSpeed"), MovedFrom(FVector::ZeroVector, FVector2D(0.f, 1.f), 0.1f).Equals(FVector(Speed * 0.1f, 0.f, 0.f), 0.1f));
	TestTrue(TEXT("往後推：後退"), MovedFrom(FVector::ZeroVector, FVector2D(0.f, -1.f), 0.1f).Equals(FVector(-Speed * 0.1f, 0.f, 0.f), 0.1f));
	TestTrue(TEXT("往右推：往右橫移，不轉向"), MovedFrom(FVector::ZeroVector, FVector2D(1.f, 0.f), 0.1f).Equals(FVector(0.f, Speed * 0.1f, 0.f), 0.1f));
	const double Half = MovedFrom(FVector::ZeroVector, FVector2D(0.f, 0.6f), 0.1f).Size();
	TestTrue(TEXT("推一半走比較慢"), Half > 0.0 && Half < Speed * 0.1f * 0.75f);
	TestEqual(TEXT("斜推不會比較快"), MovedFrom(FVector::ZeroVector, FVector2D(1.f, 1.f), 0.1f).Size(), static_cast<double>(Speed * 0.1f), 0.1);

	Camera->SetRelativeRotation(FRotator(-50.f, 90.f, 0.f)); // 低頭看櫃台、頭往右轉 90 度
	TestTrue(TEXT("往頭看的方向走，低頭不會往地板走也不會變慢"), MovedFrom(FVector::ZeroVector, FVector2D(0.f, 1.f), 0.1f).Equals(FVector(0.f, Speed * 0.1f, 0.f), 0.1f));
	Camera->SetRelativeRotation(FRotator::ZeroRotator);

	// 櫃台：頭在 x = 50，櫃台前緣在 x = 100（身體半徑 25）
	AlexCoreTests::SpawnBox(W.World, AActor::StaticClass(), FVector(150.f, 30.f, 45.f), FVector(1.f, 4.f, 0.9f), ECC_WorldStatic);
	Player->SetActorLocation(FVector::ZeroVector);
	for (int32 Frame = 0; Frame < 100; ++Frame)
	{
		Input->SmoothMove(FVector2D(0.f, 1.f), 0.011f);
	}
	TestTrue(FString::Printf(TEXT("被櫃台擋住（走了 %.1f cm，最多 25）"), Player->GetActorLocation().X), Player->GetActorLocation().X > 15.f && Player->GetActorLocation().X <= 25.1f);
	const double YBefore = Player->GetActorLocation().Y;
	Input->SmoothMove(FVector2D(1.f, 1.f), 0.05f);
	TestTrue(TEXT("斜著推會沿著櫃台滑"), Player->GetActorLocation().Y > YBefore + 1.0);

	// 真的探身到櫃台上（身體已經重疊）：不能再往裡走，但可以退出來
	TestTrue(TEXT("探進櫃台時不能再往前"), MovedFrom(FVector(35.f, 0.f, 0.f), FVector2D(0.f, 1.f), 0.011f).X <= 0.0);
	TestTrue(TEXT("探進櫃台時可以後退，不會卡住"), MovedFrom(FVector(35.f, 0.f, 0.f), FVector2D(0.f, -1.f), 0.011f).X < 0.0);
	return true;
}

// #60：手已經在客人身上再揮也要算；走路的速度不能算成出拳
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestPunch, "Restaurant.Alex.Punch.SwingInsideTarget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestPunch::RunTest(const FString& Parameters)
{
	AlexCoreTests::FAlexTestWorld W;
	AActor* Target = AlexCoreTests::SpawnBox(W.World, APawn::StaticClass(), FVector(100.f, 0.f, 100.f), FVector(0.6f), ECC_Pawn); // x 70～130
	AActor* Player = W.World->SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Player, TEXT("Root"));
	Player->SetRootComponent(Root);
	Root->RegisterComponent();
	URestaurantPunchComponent* Fist = NewObject<URestaurantPunchComponent>(Player, TEXT("Fist"));
	Fist->SetupAttachment(Root);
	Fist->SetRelativeLocation(FVector(0.f, 0.f, 100.f));
	Fist->RegisterComponent();

	constexpr float Frame = 0.02f;
	auto HitTime = [Fist, Target]() { return Fist->GetLastHitTime(Target); };
	auto Tick = [&W]() { W.Wrapper.TickTestWorld(Frame); };
	Tick();
	Tick();

	// 慢慢把手伸進去（50 cm/s）：不算出拳
	for (float X = 0.f; X <= 90.f; X += 1.f)
	{
		Fist->SetRelativeLocation(FVector(X, 0.f, 100.f));
		Tick();
	}
	TestTrue(TEXT("慢慢伸進去不算出拳"), HitTime() < 0.0);

	// 手已經在身體裡面，直接揮（15 cm / 0.02 秒 = 750 cm/s）
	Fist->SetRelativeLocation(FVector(105.f, 0.f, 100.f));
	Tick();
	const double First = HitTime();
	TestTrue(TEXT("手已經在身上再揮：打到"), First >= 0.0);
	Fist->SetRelativeLocation(FVector(90.f, 0.f, 100.f));
	Tick();
	TestEqual(TEXT("冷卻時間內不會連續扣血"), HitTime(), First);
	for (int32 Index = 0; Index < 25; ++Index)
	{
		Tick(); // 手停著 0.5 秒
	}
	TestEqual(TEXT("手停在身上不會扣血"), HitTime(), First);
	Fist->SetRelativeLocation(FVector(105.f, 0.f, 100.f));
	Tick();
	const double Second = HitTime();
	TestTrue(TEXT("冷卻後再揮一次：再打到"), Second > First);

	// 手不動，整個人走過去（蘑菇頭移動 400 cm/s）：不算出拳
	Player->SetActorLocation(FVector(-200.f, 0.f, 0.f));
	for (int32 Index = 0; Index < 25; ++Index)
	{
		Tick();
	}
	for (float X = -200.f; X <= 0.f; X += 8.f)
	{
		Player->SetActorLocation(FVector(X, 0.f, 0.f));
		Tick();
	}
	TestTrue(TEXT("走路時手速是 0"), Fist->GetHandSpeed() < 1.f);
	TestEqual(TEXT("走路把手撞上客人不算出拳"), HitTime(), Second);

	// 一幀揮過整個人（掉幀時）也要算
	for (int32 Index = 0; Index < 25; ++Index)
	{
		Tick();
	}
	Fist->SetRelativeLocation(FVector(100.f, -100.f, 100.f));
	Tick();
	for (int32 Index = 0; Index < 25; ++Index)
	{
		Tick();
	}
	const double Third = HitTime();
	Fist->SetRelativeLocation(FVector(100.f, 100.f, 100.f));
	Tick();
	TestTrue(TEXT("一幀揮穿過去也打到"), HitTime() > Third);
	return true;
}

// #31：用手抓、放、碰按鈕。用 ian 真的放置格、neil 真的按鈕元件
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestHandGrab, "Restaurant.Alex.HandGrab.GrabPlaceTouch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestHandGrab::RunTest(const FString& Parameters)
{
	AlexCoreTests::FAlexTestWorld W;
	APawn* Player = W.World->SpawnActor<APawn>();
	URestaurantInventoryComponent* Inventory = NewObject<URestaurantInventoryComponent>(Player, TEXT("Inventory"));
	Inventory->RegisterComponent();
	URestaurantHandGrabComponent* Hand = NewObject<URestaurantHandGrabComponent>(Player, TEXT("HandGrab"));
	Hand->RegisterComponent();

	const FVector A(1000.f, 0.f, 90.f);
	const FVector B(1000.f, 100.f, 90.f);
	const FVector Up(0.f, 0.f, 12.f); // 手在檯面上一點
	const FVector Away(1000.f, 50.f, 150.f);
	AItemStorageSlot* SlotA = W.World->SpawnActor<AItemStorageSlot>(A, FRotator::ZeroRotator);
	AItemStorageSlot* SlotB = W.World->SpawnActor<AItemStorageSlot>(B, FRotator::ZeroRotator);
	SlotA->SetStoredItem(ERestaurantItem::Salad);

	TestFalse(TEXT("手邊沒東西：抓不到（初代 Vive 會改成換格）"), Hand->PressGripAt(Away));
	Hand->ReleaseGripAt(Away);

	// 抓 → 原地鬆開 → 不會放回去
	TestTrue(TEXT("空手抓起放置格上的沙拉"), Hand->PressGripAt(A + Up));
	TestEqual(TEXT("沙拉在手上"), Inventory->GetSelectedItem(), ERestaurantItem::Salad);
	TestTrue(TEXT("放置格空了"), SlotA->IsEmpty());
	TestFalse(TEXT("原地鬆開：不會又放回去"), Hand->ReleaseGripAt(A + Up));
	TestEqual(TEXT("沙拉還在手上"), Inventory->GetSelectedItem(), ERestaurantItem::Salad);

	// 在空中鬆開 → 留在手上
	Hand->PressGripAt(Away);
	TestFalse(TEXT("附近沒有能放的地方：不會掉"), Hand->ReleaseGripAt(Away));
	TestEqual(TEXT("東西還在手上"), Inventory->GetSelectedItem(), ERestaurantItem::Salad);

	// 打到人的那次握拳 → 鬆開不放
	Hand->PressGripAt(Away);
	Hand->CancelPlace();
	TestFalse(TEXT("打完人鬆開：不會把東西放下去"), Hand->ReleaseGripAt(B + Up));
	TestTrue(TEXT("放置格 B 還是空的"), SlotB->IsEmpty());

	// 握著移過去鬆開 → 放下
	Hand->PressGripAt(Away);
	TestTrue(TEXT("移到放置格 B 鬆開：放下"), Hand->ReleaseGripAt(B + Up));
	TestEqual(TEXT("沙拉在 B"), SlotB->GetStoredItem(), ERestaurantItem::Salad);
	TestEqual(TEXT("手空了"), Inventory->GetSelectedItem(), ERestaurantItem::None);

	// 一次握著：從 B 抓、離開、放到 A；再抓起來、離開、回到同一格也能放
	Hand->PressGripAt(B + Up);
	Hand->UpdateGripAt(Away);
	TestTrue(TEXT("一次握著從 B 搬到 A"), Hand->ReleaseGripAt(A + Up) && SlotA->GetStoredItem() == ERestaurantItem::Salad && SlotB->IsEmpty());
	Hand->PressGripAt(A + Up);
	Hand->UpdateGripAt(Away);
	TestTrue(TEXT("離開過再回來：可以放回同一格"), Hand->ReleaseGripAt(A + Up) && SlotA->GetStoredItem() == ERestaurantItem::Salad);

	// 按鈕：碰到觸發一次，離開才能再按
	const FVector ButtonAt(2000.f, 0.f, 120.f);
	AActor* Machine = W.World->SpawnActor<AActor>();
	URestaurantGazeButtonComponent* Button = NewObject<URestaurantGazeButtonComponent>(Machine, TEXT("Button"));
	Button->GiveItem = ERestaurantItem::Coffee;
	Machine->SetRootComponent(Button);
	Button->RegisterComponent();
	Machine->SetActorLocation(ButtonAt);
	auto Count = [Inventory](ERestaurantItem Item) { return Inventory->GetSlots().FilterByPredicate([Item](ERestaurantItem It) { return It == Item; }).Num(); };
	const FVector NearButton = ButtonAt + FVector(0.f, 0.f, 14.f);
	const FVector OffButton = ButtonAt + FVector(0.f, 0.f, 60.f);
	TestFalse(TEXT("還沒碰到"), Hand->UpdateTouchAt(0, OffButton));
	TestTrue(TEXT("碰到：觸發"), Hand->UpdateTouchAt(0, NearButton));
	TestFalse(TEXT("一直碰著不會連續觸發"), Hand->UpdateTouchAt(0, NearButton));
	TestFalse(TEXT("碰著時按握把也不會再給一杯"), Hand->PressGripAt(NearButton));
	TestEqual(TEXT("只拿到一杯咖啡"), Count(ERestaurantItem::Coffee), 1);
	Hand->UpdateTouchAt(0, OffButton);
	TestFalse(TEXT("冷卻時間內不觸發"), Hand->UpdateTouchAt(1, NearButton));
	for (int32 Index = 0; Index < 30; ++Index)
	{
		W.Wrapper.TickTestWorld(0.02f);
	}
	TestTrue(TEXT("冷卻後左手也能按"), Hand->UpdateTouchAt(1, NearButton));
	TestEqual(TEXT("第二杯"), Count(ERestaurantItem::Coffee), 2);

	// 冰箱的食材：碰到不會拿，按握把才拿；手上有東西也能拿，拿了會選到那一格
	const FVector FoodAt(3000.f, 0.f, 120.f);
	AActor* Fridge = W.World->SpawnActor<AActor>();
	UGlowGazeButtonComponent* Food = NewObject<UGlowGazeButtonComponent>(Fridge, TEXT("Food"));
	Food->GiveItem = ERestaurantItem::Egg;
	Food->bRefillOnTake = true;
	Fridge->SetRootComponent(Food);
	Food->RegisterComponent();
	Fridge->SetActorLocation(FoodAt);
	Inventory->SetSelectedSlot(0);
	TestNotEqual(TEXT("手上有東西"), Inventory->GetSelectedItem(), ERestaurantItem::None);
	for (int32 Index = 0; Index < 30; ++Index)
	{
		W.Wrapper.TickTestWorld(0.02f);
	}
	TestFalse(TEXT("碰到冰箱食材不會拿"), Hand->UpdateTouchAt(0, FoodAt));
	TestEqual(TEXT("還沒有蛋"), Count(ERestaurantItem::Egg), 0);
	TestTrue(TEXT("按握把拿蛋"), Hand->PressGripAt(FoodAt));
	TestEqual(TEXT("拿到一顆蛋"), Count(ERestaurantItem::Egg), 1);
	TestEqual(TEXT("手上換成蛋"), Inventory->GetSelectedItem(), ERestaurantItem::Egg);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestSnapTurn, "Restaurant.Alex.Input.SnapTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestSnapTurn::RunTest(const FString& Parameters)
{
	AlexCoreTests::FAlexTestWorld W;
	AActor* Player = W.World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("生成測試玩家"), Player))
	{
		return false;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Player, TEXT("Root"));
	Player->SetRootComponent(Root);
	Root->RegisterComponent();
	UCameraComponent* Camera = NewObject<UCameraComponent>(Player, TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->RegisterComponent();
	Camera->SetRelativeLocation(FVector(50.f, 30.f, 170.f)); // VR 裡人不一定站在 Pawn 原點
	Player->SetActorLocation(FVector(1000.f, 500.f, 0.f));

	// 不註冊：不跑 BeginPlay（不會加電腦測試模式、不綁按鍵），只測轉身
	URestaurantPlayerInputComponent* Input = NewObject<URestaurantPlayerInputComponent>(Player);

	TestEqual(TEXT("按在中間不轉"), Input->GetSnapTurnDegreesForTrackpad(0.2f), 0.f);
	TestEqual(TEXT("按右邊轉 +45"), Input->GetSnapTurnDegreesForTrackpad(0.9f), 45.f);
	TestEqual(TEXT("按左邊轉 -45"), Input->GetSnapTurnDegreesForTrackpad(-0.6f), -45.f);

	const FVector HeadBefore = Camera->GetComponentLocation();
	Input->SnapTurn(90.f);
	TestTrue(TEXT("轉身後頭的位置不變"), Camera->GetComponentLocation().Equals(HeadBefore, 0.1f));
	TestEqual(TEXT("轉了 90 度"), FRotator::NormalizeAxis(Player->GetActorRotation().Yaw), 90.0, 0.1);

	Input->SnapTurn(-45.f);
	TestEqual(TEXT("再往左轉 45 度"), FRotator::NormalizeAxis(Player->GetActorRotation().Yaw), 45.0, 0.1);
	TestTrue(TEXT("頭的位置還是不變"), Camera->GetComponentLocation().Equals(HeadBefore, 0.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestHeldItem, "Restaurant.Alex.HeldItem.FollowsSelectedSlot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestHeldItem::RunTest(const FString& Parameters)
{
	AlexCoreTests::FAlexTestWorld W;
	AActor* Player = W.World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("生成測試玩家"), Player))
	{
		return false;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Player, TEXT("Root"));
	Player->SetRootComponent(Root);
	Root->RegisterComponent();
	UCameraComponent* Camera = NewObject<UCameraComponent>(Player, TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->RegisterComponent();
	URestaurantInventoryComponent* Inventory = NewObject<URestaurantInventoryComponent>(Player, TEXT("Inventory"));
	Inventory->RegisterComponent();
	URestaurantHeldItemComponent* Held = NewObject<URestaurantHeldItemComponent>(Player, TEXT("HeldItem"));
	Held->RegisterComponent(); // 世界已經開始，註冊時會跑 BeginPlay

	UStaticMeshComponent* Mesh = Held->GetHeldMesh();
	if (!TestNotNull(TEXT("建立了手上的模型元件"), Mesh))
	{
		return false;
	}
	TestTrue(TEXT("沒有頭盔：掛在相機底下"), Mesh->GetAttachParent() == Camera);
	TestEqual(TEXT("一開始空手"), Held->GetDisplayedItem(), ERestaurantItem::None);
	TestFalse(TEXT("空手時看不到模型"), Mesh->IsVisible());

	Inventory->SetSelectedSlot(0);
	Inventory->AddItem(ERestaurantItem::Egg); // 放進第 0 格（選中的那格）
	TestEqual(TEXT("拿到蛋：手上是蛋"), Held->GetDisplayedItem(), ERestaurantItem::Egg);
	TestTrue(TEXT("看得到蛋的模型"), Mesh->IsVisible() && Mesh->GetStaticMesh() != nullptr);

	Inventory->AddItem(ERestaurantItem::Coffee); // 第 1 格，不是選中的那格
	TestEqual(TEXT("放進別格：手上還是蛋"), Held->GetDisplayedItem(), ERestaurantItem::Egg);

	Inventory->SelectNextSlot();
	TestEqual(TEXT("換到下一格：手上是咖啡"), Held->GetDisplayedItem(), ERestaurantItem::Coffee);

	Inventory->SelectNextSlot();
	TestEqual(TEXT("換到空格：空手"), Held->GetDisplayedItem(), ERestaurantItem::None);
	TestFalse(TEXT("空格時看不到模型"), Mesh->IsVisible());

	Inventory->SetSelectedSlot(0);
	Inventory->TakeItemAt(0); // 例如交給客人
	TestEqual(TEXT("拿走選中的東西：空手"), Held->GetDisplayedItem(), ERestaurantItem::None);

	// #31：做好的菜放在碗裡，菜和碗合起來是 DishSize
	UStaticMeshComponent* Bowl = Held->GetHeldBowl();
	if (TestNotNull(TEXT("建立了碗的元件"), Bowl))
	{
		TestTrue(TEXT("碗掛在菜底下（一起移動、縮放）"), Bowl->GetAttachParent() == Mesh);
		Inventory->AddItem(ERestaurantItem::EggFriedRice); // 第 0 格（選中的那格）
		TestEqual(TEXT("拿到蛋炒飯：手上是蛋炒飯"), Held->GetDisplayedItem(), ERestaurantItem::EggFriedRice);
		TestTrue(TEXT("菜下面有碗"), Bowl->IsVisible() && Bowl->GetStaticMesh() != nullptr);
		if (Mesh->GetStaticMesh() && Bowl->GetStaticMesh())
		{
			FBox Both = Mesh->GetStaticMesh()->GetBoundingBox();
			Both += Bowl->GetStaticMesh()->GetBoundingBox();
			TestEqual(TEXT("菜＋碗最長邊 = DishSize"), static_cast<float>(Both.GetSize().GetMax() * Mesh->GetRelativeScale3D().X), Held->DishSize, 0.1f);
		}
		Inventory->TakeItemAt(0);
		Inventory->AddItem(ERestaurantItem::Rice);
		TestFalse(TEXT("食材不放碗"), Bowl->IsVisible());
		Inventory->TakeItemAt(0);
		TestFalse(TEXT("空手時沒有碗"), Bowl->IsVisible());
	}

	// #31：拖地動畫播放中，手上的拖把藏起來，播完再出現
	Inventory->AddItem(ERestaurantItem::CleaningTool);
	TestTrue(TEXT("拿著拖把：看得到"), Mesh->IsVisible());
	Held->SetHiddenWhileMopping(true);
	TestFalse(TEXT("拖地中：手上的拖把藏起來"), Mesh->IsVisible());
	Held->Refresh();
	TestFalse(TEXT("拖地中物品欄更新也不會跑出來"), Mesh->IsVisible());
	Held->SetHiddenWhileMopping(false);
	TestTrue(TEXT("拖完：拖把回到手上"), Mesh->IsVisible());
	Held->SetHiddenWhileMopping(true);
	Inventory->AddItem(ERestaurantItem::Egg); // 第 1 格
	Inventory->SelectNextSlot();
	TestTrue(TEXT("拖地中換到別的東西：照常顯示"), Mesh->IsVisible());
	Held->SetHiddenWhileMopping(false);
	Inventory->TakeItemAt(1);
	Inventory->TakeItemAt(0);
	Inventory->SetSelectedSlot(0);

	TestEqual(TEXT("菜用菜的大小"), Held->GetSizeForItem(ERestaurantItem::Salad), Held->DishSize);
	TestEqual(TEXT("電腦模式的拖把比 VR 短，不擋畫面"), Held->GetSizeForItem(ERestaurantItem::CleaningTool), 32.f);
	TestEqual(TEXT("食材用食材的大小"), Held->GetSizeForItem(ERestaurantItem::Rice), Held->IngredientSize);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAlexTestSnapToFloor, "Restaurant.Alex.Input.SnapToFloor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAlexTestSnapToFloor::RunTest(const FString& Parameters)
{
	AlexCoreTests::FAlexTestWorld W;

	// 地板：引擎的 1m 方塊，上表面在 z = 0
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	AActor* Floor = W.World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("載入方塊"), Cube) || !TestNotNull(TEXT("生成地板"), Floor))
	{
		return false;
	}
	UStaticMeshComponent* FloorMesh = NewObject<UStaticMeshComponent>(Floor, TEXT("FloorMesh"));
	FloorMesh->SetStaticMesh(Cube);
	FloorMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	FloorMesh->SetCollisionResponseToAllChannels(ECR_Block);
	Floor->SetRootComponent(FloorMesh);
	FloorMesh->RegisterComponent();
	Floor->SetActorLocation(FVector(1000.f, 500.f, -50.f));
	Floor->SetActorScale3D(FVector(10.f, 10.f, 1.f));

	// 玩家原點離地 92cm（PlayerStart 的高度），自己身上的元件不能被當成地板
	AActor* Player = W.World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("生成測試玩家"), Player))
	{
		return false;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Player, TEXT("Root"));
	Player->SetRootComponent(Root);
	Root->RegisterComponent();
	UStaticMeshComponent* Body = NewObject<UStaticMeshComponent>(Player, TEXT("Body"));
	Body->SetStaticMesh(Cube);
	Body->SetCollisionResponseToAllChannels(ECR_Block);
	Body->SetupAttachment(Root);
	Body->RegisterComponent();
	Body->SetRelativeLocation(FVector(0.f, 0.f, -40.f)); // 擋在玩家腳下
	Player->SetActorLocation(FVector(1000.f, 500.f, 92.f));

	// 不註冊：不跑 BeginPlay，只測移到地板
	URestaurantPlayerInputComponent* Input = NewObject<URestaurantPlayerInputComponent>(Player);

	TestTrue(TEXT("離地時會移動"), Input->SnapOwnerToFloor());
	TestEqual(TEXT("移到地板上"), Player->GetActorLocation().Z, 0.0, 0.5);
	TestEqual(TEXT("X 不變"), Player->GetActorLocation().X, 1000.0, 0.1);
	TestFalse(TEXT("已經在地板上：不動"), Input->SnapOwnerToFloor());

	Player->SetActorLocation(FVector(5000.f, 5000.f, 92.f)); // 地板外面
	TestFalse(TEXT("下面沒有地板：不動"), Input->SnapOwnerToFloor());
	TestEqual(TEXT("高度不變"), Player->GetActorLocation().Z, 92.0, 0.1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
