#include "Core/RestaurantPlayerInputComponent.h"

#include "Core/RestaurantDesktopModeComponent.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantHeldItemComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantPointerComponent.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "IXRTrackingSystem.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"

URestaurantPlayerInputComponent::URestaurantPlayerInputComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// 按鍵在資源裡改（/Game/Core/Input/IMC_Restaurant），見 .h 開頭的說明
	MappingContextAsset = TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Core/Input/IMC_Restaurant.IMC_Restaurant")));
	InteractActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_Interact.IA_Restaurant_Interact")));
	NextSlotActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_NextSlot.IA_Restaurant_NextSlot")));
	PreviousSlotActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_PreviousSlot.IA_Restaurant_PreviousSlot")));
	MenuActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_Menu.IA_Restaurant_Menu")));
	RecipeActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_Recipe.IA_Restaurant_Recipe")));
	TurnPressActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_TurnPress.IA_Restaurant_TurnPress")));
	TurnAxisActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_TurnAxis.IA_Restaurant_TurnAxis")));
	TurnStickActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_TurnStick.IA_Restaurant_TurnStick")));
}

bool URestaurantPlayerInputComponent::LoadInputAssets()
{
	MappingContext = MappingContextAsset.LoadSynchronous();
	InteractAction = InteractActionAsset.LoadSynchronous();
	NextSlotAction = NextSlotActionAsset.LoadSynchronous();
	PreviousSlotAction = PreviousSlotActionAsset.LoadSynchronous();
	MenuAction = MenuActionAsset.LoadSynchronous();
	RecipeAction = RecipeActionAsset.LoadSynchronous();
	TurnPressAction = TurnPressActionAsset.LoadSynchronous();
	TurnAxisAction = TurnAxisActionAsset.LoadSynchronous();
	TurnStickAction = TurnStickActionAsset.LoadSynchronous(); // 選用：沒有也能玩
	return MappingContext && InteractAction && NextSlotAction && PreviousSlotAction && MenuAction && RecipeAction
		&& TurnPressAction && TurnAxisAction;
}

void URestaurantPlayerInputComponent::BuildFallbackInput()
{
	// 資源載入失敗時的備用：執行時建立，只有鍵盤有用（OpenXR 不認執行時建立的 IMC，頭盔收不到）
	UE_LOG(LogTemp, Warning, TEXT("RestaurantInput: /Game/Core/Input 的按鍵資源載入失敗，改用執行時建立的鍵盤按鍵；VR 手把會沒反應"));

	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = Type;
		return Action;
	};
	InteractAction = MakeAction(TEXT("IA_Restaurant_Interact"), EInputActionValueType::Boolean);
	NextSlotAction = MakeAction(TEXT("IA_Restaurant_NextSlot"), EInputActionValueType::Boolean);
	PreviousSlotAction = MakeAction(TEXT("IA_Restaurant_PreviousSlot"), EInputActionValueType::Boolean);
	MenuAction = MakeAction(TEXT("IA_Restaurant_Menu"), EInputActionValueType::Boolean);
	RecipeAction = MakeAction(TEXT("IA_Restaurant_Recipe"), EInputActionValueType::Boolean); // 暫停中不觸發：暫停時配方畫面打不開
	TurnPressAction = MakeAction(TEXT("IA_Restaurant_TurnPress"), EInputActionValueType::Boolean);
	TurnAxisAction = MakeAction(TEXT("IA_Restaurant_TurnAxis"), EInputActionValueType::Axis1D);
	MenuAction->bTriggerWhenPaused = true; // 暫停中也要能按選單鍵繼續
	InteractAction->bTriggerWhenPaused = true; // 暫停選單的按鈕也能扳機選（光線暫停中只認暫停選單，見 URestaurantPointerComponent）

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Restaurant"));
	MappingContext->MapKey(InteractAction, EKeys::E);
	MappingContext->MapKey(NextSlotAction, EKeys::Tab);
	MappingContext->MapKey(PreviousSlotAction, EKeys::Q);
	MappingContext->MapKey(MenuAction, EKeys::M);
	MappingContext->MapKey(RecipeAction, EKeys::R);
}

void URestaurantPlayerInputComponent::BeginPlay()
{
	Super::BeginPlay();

	bUsingInputAssets = LoadInputAssets();
	if (!bUsingInputAssets)
	{
		BuildFallbackInput();
	}

	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &URestaurantPlayerInputComponent::HandleControllerChanged);
		Setup(Cast<APlayerController>(Pawn->GetController()));
	}

	// 沒有頭盔：自動加上電腦測試模式（有頭盔時完全不會加）
	if (bEnableDesktopMode && !URestaurantDesktopModeComponent::IsVRActive()
		&& GetOwner() && !GetOwner()->FindComponentByClass<URestaurantDesktopModeComponent>())
	{
		URestaurantDesktopModeComponent* DesktopMode = NewObject<URestaurantDesktopModeComponent>(GetOwner(), TEXT("RestaurantDesktopMode"));
		DesktopMode->RegisterComponent();
	}

	// 凝視（PLAN 6.2）：藍圖沒有掛的話自動加一個，用預設值（停留 1 秒）
	if (GetOwner() && !GetOwner()->FindComponentByClass<URestaurantGazeComponent>())
	{
		URestaurantGazeComponent* Gaze = NewObject<URestaurantGazeComponent>(GetOwner(), TEXT("RestaurantGaze"));
		Gaze->RegisterComponent();
	}

	// 手上看得到物品（PLAN 4.5、#31）：物品欄選到的那一格掛在右手；藍圖沒有掛的話自動加一個
	if (GetOwner() && !GetOwner()->FindComponentByClass<URestaurantHeldItemComponent>())
	{
		URestaurantHeldItemComponent* HeldItem = NewObject<URestaurantHeldItemComponent>(GetOwner(), TEXT("RestaurantHeldItem"));
		HeldItem->RegisterComponent();
	}

	// VR 高度（#19）：頭盔可能比 BeginPlay 晚開始顯示，所以用計時器等
	if (bSnapToFloorInVR && GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(VRStartupTimer, this, &URestaurantPlayerInputComponent::CheckVRStartup, 0.1f, /*bLoop=*/true);
	}

	// 實機除錯（#19）：手把的 interaction profile 要等執行環境綁好才知道，前 60 秒每秒看一次，換了才寫 log
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().SetTimer(XRDeviceLogTimer, this, &URestaurantPlayerInputComponent::LogXRDevices, 1.f, /*bLoop=*/true);
	}
}

void URestaurantPlayerInputComponent::LogXRDevices()
{
	XRDeviceLogElapsed += 1.f;
	if (XRDeviceLogElapsed > 60.f && GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(XRDeviceLogTimer);
	}

	IXRTrackingSystem* XR = GEngine ? GEngine->XRSystem.Get() : nullptr;
	if (!XR || !URestaurantDesktopModeComponent::IsVRActive())
	{
		return;
	}

	auto GetProfile = [this, XR](EControllerHand Hand)
	{
		FXRMotionControllerState State;
		XR->GetMotionControllerState(this, EXRSpaceType::UnrealWorldSpace, Hand, EXRControllerPoseType::Grip, State);
		return State.DeviceName.IsNone() ? FString(TEXT("(none yet)")) : State.DeviceName.ToString();
	};
	const FString Left = GetProfile(EControllerHand::Left);
	const FString Right = GetProfile(EControllerHand::Right);
	if (Left == LoggedLeftProfile && Right == LoggedRightProfile)
	{
		return;
	}
	if (LoggedLeftProfile.IsEmpty())
	{
		UE_LOG(LogTemp, Log, TEXT("RestaurantPlayerInput: XR system %s, runtime %s"), *XR->GetSystemName().ToString(), *XR->GetVersionString());
	}
	LoggedLeftProfile = Left;
	LoggedRightProfile = Right;
	UE_LOG(LogTemp, Log, TEXT("RestaurantPlayerInput: left controller profile %s, right controller profile %s"), *Left, *Right);
}

void URestaurantPlayerInputComponent::CheckVRStartup()
{
	VRStartupElapsed += 0.1f;
	if (URestaurantDesktopModeComponent::IsVRActive())
	{
		SnapOwnerToFloor();
		GetWorld()->GetTimerManager().ClearTimer(VRStartupTimer);
	}
	else if (VRStartupElapsed > 30.f)
	{
		GetWorld()->GetTimerManager().ClearTimer(VRStartupTimer); // 一直沒有頭盔：電腦測試模式自己處理高度
	}
}

bool URestaurantPlayerInputComponent::SnapOwnerToFloor()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return false;
	}

	const FVector Location = Owner->GetActorLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantSnapToFloor), false, Owner);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 10.f), Location - FVector(0.f, 0.f, 500.f), ECC_Visibility, Params))
	{
		UE_LOG(LogTemp, Warning, TEXT("RestaurantPlayerInput: no floor under %s at %s, height not adjusted"), *Owner->GetName(), *Location.ToString());
		return false;
	}

	const float Offset = Location.Z - Hit.ImpactPoint.Z;
	UE_LOG(LogTemp, Log, TEXT("RestaurantPlayerInput: pawn origin %.0f cm above floor (%s)%s"),
		Offset, *GetNameSafe(Hit.GetActor()), FMath::Abs(Offset) < 1.f ? TEXT("") : TEXT(", moved to floor"));
	if (FMath::Abs(Offset) < 1.f)
	{
		return false;
	}
	Owner->SetActorLocation(FVector(Location.X, Location.Y, Hit.ImpactPoint.Z), /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
	return true;
}

void URestaurantPlayerInputComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Teardown();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(VRStartupTimer);
		World->GetTimerManager().ClearTimer(XRDeviceLogTimer);
	}
	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		Pawn->ReceiveControllerChangedDelegate.RemoveDynamic(this, &URestaurantPlayerInputComponent::HandleControllerChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void URestaurantPlayerInputComponent::HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	Teardown();
	Setup(Cast<APlayerController>(NewController));
}

void URestaurantPlayerInputComponent::Setup(APlayerController* PC)
{
	if (!PC || !PC->IsLocalController() || BoundController.IsValid())
	{
		return;
	}

	if (ULocalPlayer* LP = PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Subsystem->AddMappingContext(MappingContext, MappingPriority);
		}
	}

	InputComp = NewObject<UEnhancedInputComponent>(GetOwner(), TEXT("RestaurantInput"));
	InputComp->RegisterComponent();
	InputComp->BindAction(InteractAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnInteract);
	InputComp->BindAction(NextSlotAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnNextSlot);
	InputComp->BindAction(PreviousSlotAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnPreviousSlot);
	InputComp->BindAction(MenuAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnMenu);
	InputComp->BindAction(RecipeAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnRecipe);
	InputComp->BindAction(TurnPressAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnTurnPress);
	InputComp->BindActionValue(TurnAxisAction); // 按下觸控板時讀左右位置
	if (TurnStickAction)
	{
		InputComp->BindAction(TurnStickAction, ETriggerEvent::Triggered, this, &URestaurantPlayerInputComponent::OnTurnStick);
		InputComp->BindAction(TurnStickAction, ETriggerEvent::Completed, this, &URestaurantPlayerInputComponent::OnTurnStickReleased);
	}
	PC->PushInputComponent(InputComp);

	BoundController = PC;
}

void URestaurantPlayerInputComponent::Teardown()
{
	if (APlayerController* PC = BoundController.Get())
	{
		if (InputComp)
		{
			PC->PopInputComponent(InputComp);
		}
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Subsystem->RemoveMappingContext(MappingContext);
			}
		}
	}
	if (InputComp)
	{
		InputComp->DestroyComponent();
		InputComp = nullptr;
	}
	BoundController.Reset();
}

URestaurantInventoryComponent* URestaurantPlayerInputComponent::GetInventory() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
}

URestaurantPointerComponent* URestaurantPlayerInputComponent::GetPointer() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<URestaurantPointerComponent>() : nullptr;
}

bool URestaurantPlayerInputComponent::Interact()
{
	URestaurantPointerComponent* Pointer = GetPointer();
	URestaurantInventoryComponent* Inventory = GetInventory();
	if (!Pointer || !Inventory)
	{
		return false;
	}

	const int32 Slot = Inventory->GetSelectedSlot();
	const ERestaurantItem Held = Inventory->GetItemAt(Slot);
	bool bInteracted = false;
	const ERestaurantItem Result = Pointer->TryInteract(Cast<APawn>(GetOwner()), Held, bInteracted);
	if (bInteracted && Result != Held)
	{
		Inventory->SetItemAt(Slot, Result);
	}
	return bInteracted;
}

void URestaurantPlayerInputComponent::OnInteract(const FInputActionValue& Value)
{
	Interact();
}

void URestaurantPlayerInputComponent::OnNextSlot(const FInputActionValue& Value)
{
	if (URestaurantInventoryComponent* Inventory = GetInventory())
	{
		Inventory->SelectNextSlot();
	}
}

void URestaurantPlayerInputComponent::OnMenu(const FInputActionValue& Value)
{
	if (ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this))
	{
		GameMode->TogglePause();
	}
}

void URestaurantPlayerInputComponent::OnRecipe(const FInputActionValue& Value)
{
	if (ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this))
	{
		GameMode->ToggleRecipe();
	}
}

float URestaurantPlayerInputComponent::GetSnapTurnDegreesForTrackpad(float TrackpadX) const
{
	if (FMath::Abs(TrackpadX) < TurnTrackpadThreshold)
	{
		return 0.f; // 按在中間：不轉
	}
	return TrackpadX > 0.f ? SnapTurnDegrees : -SnapTurnDegrees;
}

void URestaurantPlayerInputComponent::OnTurnPress(const FInputActionValue& Value)
{
	if (!InputComp || !TurnAxisAction)
	{
		return;
	}
	const float TrackpadX = InputComp->GetBoundActionValue(TurnAxisAction).Get<float>();
	const float Degrees = GetSnapTurnDegreesForTrackpad(TrackpadX);
	if (Degrees != 0.f)
	{
		SnapTurn(Degrees);
	}
}

float URestaurantPlayerInputComponent::UpdateTurnStick(float StickX)
{
	const float Magnitude = FMath::Abs(StickX);
	if (bTurnStickLatched)
	{
		if (Magnitude < TurnStickResetThreshold)
		{
			bTurnStickLatched = false; // 回到中間：下次可以再轉
		}
		return 0.f;
	}
	if (Magnitude < TurnStickThreshold)
	{
		return 0.f;
	}
	bTurnStickLatched = true;
	return StickX > 0.f ? SnapTurnDegrees : -SnapTurnDegrees;
}

void URestaurantPlayerInputComponent::OnTurnStick(const FInputActionValue& Value)
{
	const float Degrees = UpdateTurnStick(Value.Get<float>());
	if (Degrees != 0.f)
	{
		SnapTurn(Degrees);
	}
}

void URestaurantPlayerInputComponent::OnTurnStickReleased(const FInputActionValue& Value)
{
	UpdateTurnStick(0.f); // 放開（值變 0）時 Triggered 不會再來，在這裡解除
}

void URestaurantPlayerInputComponent::SnapTurn(float Degrees)
{
	AActor* Owner = GetOwner();
	if (!Owner || Degrees == 0.f)
	{
		return;
	}

	// 以頭為中心轉：VR 裡相機不在 Pawn 原點，只轉 Actor 的話人會被甩到旁邊
	const UCameraComponent* Camera = Owner->FindComponentByClass<UCameraComponent>();
	const FVector Pivot = Camera ? Camera->GetComponentLocation() : Owner->GetActorLocation();

	const FRotator Delta(0.f, Degrees, 0.f);
	const FVector NewLocation = Pivot + Delta.RotateVector(Owner->GetActorLocation() - Pivot);
	const FRotator NewRotation = (Delta.Quaternion() * Owner->GetActorQuat()).Rotator();
	Owner->SetActorLocationAndRotation(NewLocation, NewRotation, /*bSweep=*/false, nullptr, ETeleportType::TeleportPhysics);
}

void URestaurantPlayerInputComponent::OnPreviousSlot(const FInputActionValue& Value)
{
	if (URestaurantInventoryComponent* Inventory = GetInventory())
	{
		Inventory->SelectPreviousSlot();
	}
}
