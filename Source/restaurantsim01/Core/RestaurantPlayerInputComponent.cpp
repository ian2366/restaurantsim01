#include "Core/RestaurantPlayerInputComponent.h"

#include "Core/RestaurantDesktopModeComponent.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantHandGrabComponent.h"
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
	PrimaryComponentTick.bCanEverTick = true; // 平滑移動；暫停中不 Tick，所以暫停時不能走
	PrimaryComponentTick.TickGroup = TG_PrePhysics;

	// 按鍵在資源裡改（/Game/Core/Input/IMC_Restaurant），見 .h 開頭的說明
	MappingContextAsset = TSoftObjectPtr<UInputMappingContext>(FSoftObjectPath(TEXT("/Game/Core/Input/IMC_Restaurant.IMC_Restaurant")));
	InteractActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_Interact.IA_Restaurant_Interact")));
	NextSlotActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_NextSlot.IA_Restaurant_NextSlot")));
	PreviousSlotActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_PreviousSlot.IA_Restaurant_PreviousSlot")));
	MenuActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_Menu.IA_Restaurant_Menu")));
	RecipeActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_Recipe.IA_Restaurant_Recipe")));
	TurnPressActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_TurnPress.IA_Restaurant_TurnPress")));
	TurnAxisActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_TurnAxis.IA_Restaurant_TurnAxis")));
	TrackpadYActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_TrackpadY.IA_Restaurant_TrackpadY")));
	TurnLeftActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_TurnLeft.IA_Restaurant_TurnLeft")));
	TurnRightActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_TurnRight.IA_Restaurant_TurnRight")));
	MoveForwardActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_MoveForward.IA_Restaurant_MoveForward")));
	MoveRightActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_MoveRight.IA_Restaurant_MoveRight")));
	SlotStickActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_SlotStick.IA_Restaurant_SlotStick")));
	GrabActionAsset = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Core/Input/IA_Restaurant_Grab.IA_Restaurant_Grab")));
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
	// 移動、轉向、換格的蘑菇頭動作：缺了還是能用其他按鍵玩，所以不算載入失敗
	TrackpadYAction = TrackpadYActionAsset.LoadSynchronous();
	TurnLeftAction = TurnLeftActionAsset.LoadSynchronous();
	TurnRightAction = TurnRightActionAsset.LoadSynchronous();
	MoveForwardAction = MoveForwardActionAsset.LoadSynchronous();
	MoveRightAction = MoveRightActionAsset.LoadSynchronous();
	SlotStickAction = SlotStickActionAsset.LoadSynchronous();
	GrabAction = GrabActionAsset.LoadSynchronous();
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

	// 用手抓、用手按（#31）：只有 VR 時有作用；藍圖沒有掛的話自動加一個
	if (GetOwner() && !GetOwner()->FindComponentByClass<URestaurantHandGrabComponent>())
	{
		URestaurantHandGrabComponent* HandGrab = NewObject<URestaurantHandGrabComponent>(GetOwner(), TEXT("RestaurantHandGrab"));
		HandGrab->RegisterComponent();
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
	InputComp->BindAction(TurnPressAction, ETriggerEvent::Completed, this, &URestaurantPlayerInputComponent::OnTurnReleased);
	if (TurnLeftAction)
	{
		InputComp->BindAction(TurnLeftAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnTurnLeft);
	}
	if (TurnRightAction)
	{
		InputComp->BindAction(TurnRightAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnTurnRight);
	}
	InputComp->BindAction(NextSlotAction, ETriggerEvent::Completed, this, &URestaurantPlayerInputComponent::OnGrabReleased); // 初代 Vive 兼用，見 OnNextSlot
	if (GrabAction)
	{
		InputComp->BindAction(GrabAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnGrab);
		InputComp->BindAction(GrabAction, ETriggerEvent::Completed, this, &URestaurantPlayerInputComponent::OnGrabReleased);
	}
	if (SlotStickAction)
	{
		InputComp->BindAction(SlotStickAction, ETriggerEvent::Triggered, this, &URestaurantPlayerInputComponent::OnSlotStick);
		InputComp->BindAction(SlotStickAction, ETriggerEvent::Completed, this, &URestaurantPlayerInputComponent::OnSlotStickReleased);
	}
	for (const UInputAction* Axis : { TrackpadYAction.Get(), MoveForwardAction.Get(), MoveRightAction.Get() })
	{
		if (Axis)
		{
			InputComp->BindActionValue(Axis); // TickComponent、OnTurnPress 用 GetAxisValue 讀
		}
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
	bTrackpadMoving = false;
	bSlotStickLatched = false;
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
	const URestaurantPointerComponent* Pointer = GetPointer();
	return Pointer && URestaurantPointerComponent::InteractWith(Pointer->GetHoveredTarget(), Cast<APawn>(GetOwner()));
}

URestaurantHandGrabComponent* URestaurantPlayerInputComponent::GetHandGrab() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<URestaurantHandGrabComponent>() : nullptr;
}

void URestaurantPlayerInputComponent::OnGrab(const FInputActionValue& Value)
{
	if (URestaurantHandGrabComponent* HandGrab = GetHandGrab())
	{
		HandGrab->PressGrip();
	}
}

void URestaurantPlayerInputComponent::OnGrabReleased(const FInputActionValue& Value)
{
	if (URestaurantHandGrabComponent* HandGrab = GetHandGrab())
	{
		HandGrab->ReleaseGrip();
	}
}

void URestaurantPlayerInputComponent::OnInteract(const FInputActionValue& Value)
{
	Interact();
}

void URestaurantPlayerInputComponent::OnNextSlot(const FInputActionValue& Value)
{
	// 初代 Vive 的右握把要兼用：手邊有能抓／放的東西就抓放，沒有才換格（電腦模式的 Tab 一定是換格）
	URestaurantHandGrabComponent* HandGrab = GetHandGrab();
	if (HandGrab && HandGrab->PressGrip())
	{
		return;
	}
	if (HandGrab)
	{
		HandGrab->CancelPlace(); // 這次是換格，鬆開時不要把新選到的東西放下去
	}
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

float URestaurantPlayerInputComponent::GetAxisValue(const UInputAction* Action) const
{
	return InputComp && Action ? InputComp->GetBoundActionValue(Action).Get<float>() : 0.f;
}

bool URestaurantPlayerInputComponent::IsTrackpadMovePress(FVector2D Trackpad) const
{
	return FMath::Abs(Trackpad.Y) >= TurnTrackpadThreshold && FMath::Abs(Trackpad.Y) > FMath::Abs(Trackpad.X);
}

void URestaurantPlayerInputComponent::OnTurnPress(const FInputActionValue& Value)
{
	const FVector2D Trackpad(GetAxisValue(TurnAxisAction), GetAxisValue(TrackpadYAction));
	if (IsTrackpadMovePress(Trackpad))
	{
		bTrackpadMoving = true; // 按住期間 TickComponent 往手指的方向走
		return;
	}
	SnapTurn(GetSnapTurnDegreesForTrackpad(Trackpad.X));
}

void URestaurantPlayerInputComponent::OnTurnReleased(const FInputActionValue& Value)
{
	bTrackpadMoving = false;
}

void URestaurantPlayerInputComponent::OnTurnLeft(const FInputActionValue& Value)
{
	SnapTurn(-SnapTurnDegrees);
}

void URestaurantPlayerInputComponent::OnTurnRight(const FInputActionValue& Value)
{
	SnapTurn(SnapTurnDegrees);
}

int32 URestaurantPlayerInputComponent::UpdateSlotStick(float StickX)
{
	const float Magnitude = FMath::Abs(StickX);
	if (bSlotStickLatched)
	{
		if (Magnitude < SlotStickResetThreshold)
		{
			bSlotStickLatched = false; // 回到中間：下次可以再換
		}
		return 0;
	}
	if (Magnitude < SlotStickThreshold)
	{
		return 0;
	}
	bSlotStickLatched = true;
	return StickX > 0.f ? 1 : -1;
}

void URestaurantPlayerInputComponent::OnSlotStick(const FInputActionValue& Value)
{
	const int32 Step = UpdateSlotStick(Value.Get<float>());
	URestaurantInventoryComponent* Inventory = Step != 0 ? GetInventory() : nullptr;
	if (!Inventory)
	{
		return;
	}
	if (Step > 0)
	{
		Inventory->SelectNextSlot();
	}
	else
	{
		Inventory->SelectPreviousSlot();
	}
}

void URestaurantPlayerInputComponent::OnSlotStickReleased(const FInputActionValue& Value)
{
	UpdateSlotStick(0.f); // 放開（值變 0）時 Triggered 不會再來，在這裡解除
}

void URestaurantPlayerInputComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	FVector2D Input(GetAxisValue(MoveRightAction), GetAxisValue(MoveForwardAction));
	if (bTrackpadMoving)
	{
		// 觸控板是「按哪裡往哪走」：手指位置只決定方向，速度固定
		Input += FVector2D(GetAxisValue(TurnAxisAction), GetAxisValue(TrackpadYAction)).GetSafeNormal();
	}
	SmoothMove(Input, DeltaTime);
}

bool URestaurantPlayerInputComponent::SmoothMove(FVector2D Input, float DeltaTime)
{
	AActor* Owner = GetOwner();
	const float Amount = FMath::Min(static_cast<float>(Input.Size()), 1.f);
	if (!Owner || DeltaTime <= 0.f || Amount <= MoveDeadZone)
	{
		return false;
	}
	// 過了死區從 0 開始加速，不會一推就突然衝出去
	const float Speed = MoveSpeed * (Amount - MoveDeadZone) / (1.f - MoveDeadZone);

	const UCameraComponent* Camera = Owner->FindComponentByClass<UCameraComponent>();
	const FVector Head = Camera ? Camera->GetComponentLocation() : Owner->GetActorLocation();
	const FRotator YawOnly(0.f, Camera ? Camera->GetComponentRotation().Yaw : Owner->GetActorRotation().Yaw, 0.f);
	const FVector Direction = YawOnly.RotateVector(FVector(Input.Y, Input.X, 0.f)).GetSafeNormal();

	// VR 的 Pawn 原點在地板上（SnapOwnerToFloor），身體在頭的正下方，不一定在原點
	const FVector Feet(Head.X, Head.Y, Owner->GetActorLocation().Z);
	return MoveWithCollision(Owner, Feet, Direction * Speed * DeltaTime, MoveBodyRadius);
}

bool URestaurantPlayerInputComponent::MoveWithCollision(AActor* Owner, const FVector& Feet, const FVector& Delta, float BodyRadius)
{
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}

	// 用一個膠囊代表身體（離地 10～100 cm）
	const FVector Body = Feet + FVector(0.f, 0.f, 55.f);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(BodyRadius, 45.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantPlayerMove), false, Owner);

	for (const FVector& Step : { Delta, FVector(Delta.X, 0.f, 0.f), FVector(0.f, Delta.Y, 0.f) })
	{
		if (Step.IsNearlyZero(UE_KINDA_SMALL_NUMBER))
		{
			continue;
		}
		FHitResult Hit;
		const bool bHit = World->SweepSingleByChannel(Hit, Body, Body + Step, FQuat::Identity, ECC_Pawn, Shape, Params);
		// VR 裡人可以真的探身到櫃台上（或客人走過來貼著）：已經重疊時允許往外走，不然會卡住
		if (!bHit || (Hit.bStartPenetrating && FVector::DotProduct(Step, Hit.Normal) > 0.f))
		{
			Owner->AddActorWorldOffset(Step);
			return true;
		}
	}
	return false;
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
