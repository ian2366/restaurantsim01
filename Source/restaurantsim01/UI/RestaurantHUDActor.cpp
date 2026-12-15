#include "UI/RestaurantHUDActor.h"

#include "UI/GazeRingWidget.h"
#include "UI/InventoryBarWidget.h"
#include "UI/RatingBarWidget.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantDesktopModeComponent.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Interaction/ItemFlyout.h"
#include "Interaction/NeilItemVisuals.h"
#include "Systems/Customer.h"
#include "Systems/ItemNameLibrary.h"
#include "UI/RestaurantHUDSubsystem.h"
#include "UI/PauseMenuActor.h"
#include "UI/ResultsActor.h"
#include "UI/StartMenuActor.h"

#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "MotionControllerComponent.h"

ARestaurantHUDActor::ARestaurantHUDActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	DebugHand = CreateDefaultSubobject<USceneComponent>(TEXT("DebugHand"));
	DebugHand->SetupAttachment(Root);

	RatingPanel = CreateDefaultSubobject<UWidgetComponent>(TEXT("RatingPanel"));
	RatingPanel->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(RatingPanel);
	RatingPanel->SetWidgetClass(URatingBarWidget::StaticClass());
	RatingPanel->SetDrawSize(URatingBarWidget::DesignSize);

	InventoryPanel = CreateDefaultSubobject<UWidgetComponent>(TEXT("InventoryPanel"));
	InventoryPanel->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(InventoryPanel);
	InventoryPanel->SetWidgetClass(UInventoryBarWidget::StaticClass());
	InventoryPanel->SetDrawSize(UInventoryBarWidget::ComputeDesignSize(UInventoryBarWidget::DefaultSlotCount));

	GazePanel = CreateDefaultSubobject<UWidgetComponent>(TEXT("GazePanel"));
	GazePanel->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(GazePanel);
	GazePanel->SetWidgetClass(UGazeRingWidget::StaticClass());
	GazePanel->SetDrawSize(UGazeRingWidget::DesignSize);
	GazePanel->SetTranslucentSortPriority(101); // 跟評分條、物品欄重疊時畫在最上面
}

void ARestaurantHUDActor::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* NoDepth = FRestaurantUIStyle::GetNoDepthWidgetMaterial())
	{
		RatingPanel->SetMaterial(0, NoDepth);
		InventoryPanel->SetMaterial(0, NoDepth);
		GazePanel->SetMaterial(0, NoDepth);
		UE_LOG(LogRestaurantUI, Log, TEXT("HUD: using %s (always drawn on top)"), *NoDepth->GetPathName());
	}
	else
	{
		UE_LOG(LogRestaurantUI, Warning, TEXT("HUD: %s not found, HUD can be hidden behind scene objects"), FRestaurantUIStyle::NoDepthWidgetMaterialPath);
	}
	ApplyPanelTransform(RatingPanel, RatingPanelOffset, RatingPanelWorldWidth);
	ApplyPanelTransform(InventoryPanel, InventoryDesktopOffset, InventoryDesktopWorldWidth);
	TryAttachToPlayerCamera();
}

void ARestaurantHUDActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Pawn 還沒生成、被換掉、或相機不見了 → 重新掛
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Pawn != AttachedPawn.Get() || !AttachedCamera.IsValid())
	{
		TryAttachToPlayerCamera();
	}

	ApplyDebugActions();
#if !UE_BUILD_SHIPPING
	if (DebugFlyoutItem != ERestaurantItem::None && !(GetWorld() && GetWorld()->IsPaused()))
	{
		DebugFlyoutLandIn -= DeltaSeconds;
		if (DebugFlyoutLandIn <= 0.f)
		{
			NotifyItemFlyoutLanded(this, DebugFlyoutItem);
			DebugFlyoutItem = ERestaurantItem::None;
		}
	}
#endif
	UpdateWidgets(DeltaSeconds);
	BroadcastDisplayedItems();
	UpdateInventoryPlacement(DeltaSeconds);
	UpdateInventoryVisibility();
	UpdateGazePanel(DeltaSeconds);
}

bool ARestaurantHUDActor::IsAnyMenuOpen() const
{
	const URestaurantHUDSubsystem* HUD = GetWorld() ? GetWorld()->GetSubsystem<URestaurantHUDSubsystem>() : nullptr;
	if (!HUD)
	{
		return false;
	}
	const ARestaurantStartMenuActor* StartMenu = HUD->GetStartMenu();
	const ARestaurantPauseMenuActor* PauseMenu = HUD->GetPauseMenu();
	const ARestaurantResultsActor* Results = HUD->GetResults();
	return (StartMenu && StartMenu->IsMenuOpen())
		|| (PauseMenu && PauseMenu->IsMenuOpen())
		|| (Results && Results->IsResultsOpen());
}

void ARestaurantHUDActor::UpdateInventoryVisibility()
{
	// 選單開著時不能拿東西，物品欄藏起來；不然電腦模式下物品欄會蓋住選單下緣（材質不做深度測試，永遠畫在最上面）
	const bool bShow = !IsAnyMenuOpen();
	if (InventoryPanel && InventoryPanel->IsVisible() != bShow)
	{
		InventoryPanel->SetVisibility(bShow);
		UE_LOG(LogRestaurantUI, Log, TEXT("HUD: inventory panel %s"), bShow ? TEXT("shown (menus closed)") : TEXT("hidden (menu open)"));
	}
}

URestaurantGazeComponent* ARestaurantHUDActor::GetPlayerGaze() const
{
	APawn* Pawn = AttachedPawn.Get();
	return Pawn ? Pawn->FindComponentByClass<URestaurantGazeComponent>() : nullptr;
}

UGazeRingWidget* ARestaurantHUDActor::GetGazeWidget() const
{
	return GazePanel ? Cast<UGazeRingWidget>(GazePanel->GetUserWidgetObject()) : nullptr;
}

void ARestaurantHUDActor::UpdateGazePanel(float DeltaSeconds)
{
	UGazeRingWidget* Widget = GetGazeWidget();
	UCameraComponent* Camera = AttachedCamera.Get();
	URestaurantGazeComponent* Gaze = GetPlayerGaze();
	if (!Widget || !Camera)
	{
		return;
	}

	// 進度圈正常了才關掉 alex 的暫用準心（每個凝視元件只關一次；換 Pawn 會再關一次）
	if (Gaze && bHideCoreReticle && ReticleHiddenOn.Get() != Gaze)
	{
		Gaze->bShowReticle = false;
		ReticleHiddenOn = Gaze;
		UE_LOG(LogRestaurantUI, Log, TEXT("GazeRing: using HUD gaze ring, hid core reticle on %s"), *Gaze->GetPathName());
	}

	// 中央小圓點：VR 才顯示（電腦測試模式 alex 已經畫了準心）
	APawn* Pawn = AttachedPawn.Get();
	const bool bVR = URestaurantDesktopModeComponent::IsVRActive()
		&& Pawn && !Pawn->FindComponentByClass<URestaurantDesktopModeComponent>();
	Widget->SetShowCenterDot(bVR);

	// 資料
	const bool bHasTarget = Gaze && Gaze->GetGazeTarget() != nullptr;
	const float Progress = bHasTarget ? Gaze->GetGazeProgress() : 0.f;
	const FText Text = bHasTarget ? Gaze->GetGazeText() : FText::GetEmpty();
	if (Widget->TickHUD(DeltaSeconds, bHasTarget, Progress, Text))
	{
		GazePanel->RequestRedraw();
	}

	// 距離：放在正在看的東西上（VR 裡眼睛不用在物體和圈之間來回對焦），畫面上的大小固定
	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + Camera->GetForwardVector() * GazeRingMaxDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantHUDGazeRing), false, Pawn);
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	const ECollisionChannel Channel = Gaze ? Gaze->TraceChannel.GetValue() : ECC_Visibility;
	const float Wanted = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, Channel, Params)
		? Hit.Distance : GazeRingDefaultDistance;
	GazeRingDistance = FMath::Clamp(Wanted, GazeRingMinDistance, GazeRingMaxDistance);

	const float PixelsToCm = GazeRingDiameter / FMath::Max(UGazeRingWidget::RingDiameter, 1.f); // 1.5 公尺時
	const float Scale = PixelsToCm * GazeRingDistance / 150.f;
	GazePanel->SetRelativeTransform(FTransform(FRotator(0.f, 180.f, 0.f), FVector(GazeRingDistance, 0.f, 0.f), FVector(Scale)));
}

void ARestaurantHUDActor::TryAttachToPlayerCamera()
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		AttachedPawn.Reset();
		AttachedCamera.Reset();
		SetActorHiddenInGame(true); // 沒有相機時先藏起來，避免飄在世界原點
		return;
	}

	if (Camera == AttachedCamera.Get())
	{
		AttachedPawn = Pawn;
		return;
	}

	AttachToComponent(Camera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	SetActorRelativeTransform(FTransform::Identity);
	SetActorHiddenInGame(false);
	AttachedPawn = Pawn;
	AttachedCamera = Camera;
	bInventoryPlacementValid = false; // 換了 Pawn：物品欄重新決定擺法

	UE_LOG(LogRestaurantUI, Log, TEXT("HUD: attached to %s.%s (rating panel offset %s, %.0f cm away)"),
		*Pawn->GetName(), *Camera->GetName(), *RatingPanelOffset.ToCompactString(), RatingPanelOffset.Size());
}

void ARestaurantHUDActor::UpdateWidgets(float DeltaSeconds)
{
	if (URatingBarWidget* Rating = GetRatingWidget())
	{
		if (Rating->TickHUD(DeltaSeconds))
		{
			RatingPanel->RequestRedraw();
		}
	}

	if (UInventoryBarWidget* Inventory = GetInventoryWidget())
	{
		if (Inventory->TickHUD(DeltaSeconds))
		{
			InventoryPanel->RequestRedraw();
		}

		// 格數變了（alex 改 SlotCount）→ 調整 Draw Size，並重新算位置和大小
		const FVector2D WantedSize = Inventory->GetDesignSize();
		if (!InventoryPanel->GetDrawSize().Equals(WantedSize, 0.5))
		{
			InventoryPanel->SetDrawSize(WantedSize);
			InventoryPanel->RequestRedraw();
			bInventoryPlacementValid = false;
		}
	}
}

USceneComponent* ARestaurantHUDActor::FindLeftHandController(APawn* Pawn) const
{
	if (!Pawn)
	{
		return nullptr;
	}

	// BP_RestaurantPawn 有 MotionControllerLeftGrip、MotionControllerLeftAim……
	// 要的是 Grip（手握的位置），Aim 是指向用的，方向不同
	TInlineComponentArray<UMotionControllerComponent*> Controllers(Pawn);
	UMotionControllerComponent* Best = nullptr;
	int32 BestScore = 0;
	for (UMotionControllerComponent* Controller : Controllers)
	{
		const FString Source = Controller->MotionSource.ToString();
		const FString Name = Controller->GetName();
		int32 Score = 0;
		if (Source.Equals(TEXT("Left"), ESearchCase::IgnoreCase) || Source.Equals(TEXT("LeftGrip"), ESearchCase::IgnoreCase))
		{
			Score += 2;
		}
		if (Name.Contains(TEXT("LeftGrip")))
		{
			Score += 1;
		}
		if (Score > BestScore)
		{
			Best = Controller;
			BestScore = Score;
		}
	}
	return Best;
}

void ARestaurantHUDActor::UpdateInventoryPlacement(float DeltaSeconds)
{
	APawn* Pawn = AttachedPawn.Get();
	UCameraComponent* Camera = AttachedCamera.Get();
	if (!Pawn || !Camera || !InventoryPanel)
	{
		return;
	}

	// 鏡頭朝向的水平角度。幾乎正上、正下看時水平方向不準，沿用上一次的角度
	const FVector CameraForward = Camera->GetForwardVector();
	const FVector FlatForward(CameraForward.X, CameraForward.Y, 0.f);
	const bool bHasFlatForward = FlatForward.SizeSquared() > FMath::Square(0.3f);
	const float CameraYaw = bHasFlatForward ? static_cast<float>(FlatForward.Rotation().Yaw) : InventoryYaw;

	const bool bWantBelowView = WantsVRPanels();
	if (!bInventoryPlacementValid || bWantBelowView != bInventoryBelowView)
	{
		bInventoryBelowView = bWantBelowView;
		bInventoryPlacementValid = true;
		const FVector2D DrawSize = InventoryPanel->GetDrawSize();
		if (bInventoryBelowView)
		{
			// 不掛在相機（也不掛在手）底下：位置每幀自己算，VR 的 Late Update 不會讓它跟著頭晃
			InventoryPanel->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			InventoryPanel->SetWorldScale3D(FVector(DrawSize.X > 0.f ? InventoryVRWorldWidth / DrawSize.X : 0.05f));
			InventoryYaw = CameraYaw; // 一開始直接放在正前方
			bInventoryFollowing = false;
		}
		else
		{
			InventoryPanel->AttachToComponent(Root, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			ApplyPanelTransform(InventoryPanel, InventoryDesktopOffset, InventoryDesktopWorldWidth);
		}

		UE_LOG(LogRestaurantUI, Log, TEXT("HUD: inventory panel %s"), bInventoryBelowView
			? *FString::Printf(TEXT("below the view (VR: %.0f cm away, %.0f deg down, follows the body past %.0f deg)"),
				InventoryVRDistance, InventoryVRDownAngle, InventoryFollowDeadZone)
			: *FString::Printf(TEXT("on camera (offset %s, %.0f cm away)"), *InventoryDesktopOffset.ToCompactString(), InventoryDesktopOffset.Size()));
	}

	if (!bInventoryBelowView)
	{
		return;
	}

	// 只跟著身體轉：頭轉超過 InventoryFollowDeadZone 才開始跟，跟到剩 3° 以內停下（#60）
	const float Delta = FMath::FindDeltaAngleDegrees(InventoryYaw, CameraYaw);
	if (bHasFlatForward && FMath::Abs(Delta) > InventoryFollowDeadZone)
	{
		bInventoryFollowing = true;
	}
	if (bInventoryFollowing)
	{
		const float Alpha = FMath::Clamp(DeltaSeconds * InventoryFollowSpeed, 0.f, 1.f);
		InventoryYaw = FRotator::NormalizeAxis(InventoryYaw + Delta * Alpha);
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(InventoryYaw, CameraYaw)) < 3.f)
		{
			bInventoryFollowing = false;
		}
	}

	const FVector Eye = Camera->GetComponentLocation();
	const FVector Direction = FRotator(-InventoryVRDownAngle, InventoryYaw, 0.f).Vector();
	const FVector Location = Eye + Direction * InventoryVRDistance;
	// 面向眼睛、上緣保持水平
	const FQuat Rotation = FRotationMatrix::MakeFromXZ(-Direction, FVector::UpVector).ToQuat();
	InventoryPanel->SetWorldLocationAndRotation(Location, Rotation);
}

bool ARestaurantHUDActor::WantsVRPanels() const
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return false;
	}
#if !UE_BUILD_SHIPPING
	if (bDebugForceHandPanels)
	{
		return true;
	}
#endif
	return URestaurantDesktopModeComponent::IsVRActive() && !Pawn->FindComponentByClass<URestaurantDesktopModeComponent>();
}

USceneComponent* ARestaurantHUDActor::FindPanelHand() const
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Pawn)
	{
		return nullptr;
	}
#if !UE_BUILD_SHIPPING
	if (bDebugForceHandPanels && !DebugHandOffset.IsZero())
	{
		DebugHand->SetRelativeLocationAndRotation(DebugHandOffset, DebugHandRotation); // Root 跟著相機
		return DebugHand;
	}
#endif
	return WantsVRPanels() ? FindLeftHandController(Pawn) : nullptr;
}

bool ARestaurantHUDActor::GetDisplayedItemAt(const UObject* WorldContextObject, int32 SlotIndex, ERestaurantItem& OutItem)
{
	OutItem = ERestaurantItem::None;
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const URestaurantHUDSubsystem* HUD = World ? World->GetSubsystem<URestaurantHUDSubsystem>() : nullptr;
	const ARestaurantHUDActor* HUDActor = HUD ? HUD->GetHUDActor() : nullptr;
	const UInventoryBarWidget* Widget = HUDActor ? HUDActor->GetInventoryWidget() : nullptr;
	if (!Widget || !Widget->IsReady() || SlotIndex < 0 || SlotIndex >= Widget->GetSlotCount())
	{
		return false;
	}
	OutItem = Widget->GetDisplayedItem(SlotIndex);
	return true;
}

void ARestaurantHUDActor::BroadcastDisplayedItems()
{
	const UInventoryBarWidget* Widget = GetInventoryWidget();
	if (!Widget || !Widget->IsReady())
	{
		return;
	}
	const int32 Count = Widget->GetSlotCount();
	LastDisplayedItems.SetNumZeroed(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const ERestaurantItem Item = Widget->GetDisplayedItem(Index);
		if (LastDisplayedItems[Index] != Item)
		{
			LastDisplayedItems[Index] = Item;
			OnDisplayedItemChanged.Broadcast(Index, Item);
		}
	}
}

void ARestaurantHUDActor::ExpectItemFlyout(const UObject* WorldContextObject, ERestaurantItem Item, float MaxWaitSeconds)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const URestaurantHUDSubsystem* HUD = World ? World->GetSubsystem<URestaurantHUDSubsystem>() : nullptr;
	const ARestaurantHUDActor* HUDActor = HUD ? HUD->GetHUDActor() : nullptr;
	if (UInventoryBarWidget* Widget = HUDActor ? HUDActor->GetInventoryWidget() : nullptr)
	{
		// 沒有模型就不會有東西飛過來（AItemFlyout::Spawn 回傳 nullptr），也不會有「飛到了」的通知：不要等。
		// 打包版漏掉模型時（#54 的菜、蔥），不然那一格會空著等到逾時
		if (!UNeilItemVisuals::GetItemMesh(Item))
		{
			UE_LOG(LogRestaurantUI, Warning, TEXT("Inventory: no mesh for %s (not packaged?), showing it without the fly-in"), *UItemNameLibrary::GetItemCodeName(Item));
			return;
		}
		Widget->ExpectItemFlyout(Item, MaxWaitSeconds);
	}
}

void ARestaurantHUDActor::NotifyItemFlyoutLanded(const UObject* WorldContextObject, ERestaurantItem Item)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const URestaurantHUDSubsystem* HUD = World ? World->GetSubsystem<URestaurantHUDSubsystem>() : nullptr;
	const ARestaurantHUDActor* HUDActor = HUD ? HUD->GetHUDActor() : nullptr;
	if (UInventoryBarWidget* Widget = HUDActor ? HUDActor->GetInventoryWidget() : nullptr)
	{
		Widget->NotifyItemFlyoutLanded(Item);
	}
}

FVector ARestaurantHUDActor::GetInventorySlotWorldLocation(int32 SlotIndex) const
{
	UInventoryBarWidget* Widget = GetInventoryWidget();
	if (!Widget || !InventoryPanel)
	{
		return GetActorLocation();
	}

	// UWidgetComponent 的換算（引擎 GetLocalHitLocation 的反向）：
	//   Widget 像素 X = Pivot.X * 寬 - 本地 Y；Widget 像素 Y = Pivot.Y * 高 - 本地 Z
	const int32 Clamped = FMath::Clamp(SlotIndex, 0, FMath::Max(Widget->GetSlotCount() - 1, 0));
	const FVector2D Pixel = Widget->GetSlotCenter(Clamped);
	const FVector2D DrawSize = InventoryPanel->GetDrawSize();
	const FVector2D Pivot = InventoryPanel->GetPivot();
	const FVector Local(0.f, Pivot.X * DrawSize.X - Pixel.X, Pivot.Y * DrawSize.Y - Pixel.Y);
	return InventoryPanel->GetComponentTransform().TransformPosition(Local);
}

void ARestaurantHUDActor::ApplyPanelTransform(UWidgetComponent* Panel, const FVector& Offset, float WorldWidth)
{
	if (!Panel)
	{
		return;
	}

	// 面板放在 Offset，正面朝向相機（WidgetComponent 的正面是 +X，所以轉向「指回相機」的方向）
	const FVector2D DrawSize = Panel->GetDrawSize();
	const FRotator FaceCamera = (-Offset).GetSafeNormal().Rotation();
	const float Scale = DrawSize.X > 0.f ? WorldWidth / DrawSize.X : 0.05f;
	Panel->SetRelativeTransform(FTransform(FaceCamera, Offset, FVector(Scale)));
}

URatingBarWidget* ARestaurantHUDActor::GetRatingWidget() const
{
	return RatingPanel ? Cast<URatingBarWidget>(RatingPanel->GetUserWidgetObject()) : nullptr;
}

UInventoryBarWidget* ARestaurantHUDActor::GetInventoryWidget() const
{
	return InventoryPanel ? Cast<UInventoryBarWidget>(InventoryPanel->GetUserWidgetObject()) : nullptr;
}

URestaurantInventoryComponent* ARestaurantHUDActor::GetPlayerInventory() const
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	return Pawn ? Pawn->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
}

// ---- 測試用 ----

void ARestaurantHUDActor::ApplyDebugActions()
{
	// 勾選框當按鈕用：先轉成要做的事，再全部歸零
	int32 RatingDelta = DebugRatingDelta;
	if (bDebugAddFive)
	{
		RatingDelta += 5;
	}
	if (bDebugSubtractTwentyFive)
	{
		RatingDelta -= 25;
	}
	ERestaurantItem GiveItem = DebugGiveItem;
	if (bDebugGiveRandomItem && GiveItem == ERestaurantItem::None)
	{
		GiveItem = static_cast<ERestaurantItem>(FMath::RandRange(1, static_cast<int32>(ERestaurantItem::CleanBowl)));
	}
	const bool bGiveWithFlyout = bDebugGiveItemWithFlyout;
	const bool bLogSlots = bDebugLogSlotLocations;
	const bool bLogGaze = bDebugLogGaze;
	const bool bClearSelected = bDebugClearSelectedSlot;
	const bool bSelectNext = bDebugSelectNextSlot;
	const bool bToggleOrder = bDebugToggleNearestOrder;
	const bool bDamageCustomer = bDebugDamageNearestCustomer;
	const bool bServeCustomer = bDebugServeNearestCustomer;
	const bool bWrongItemCustomer = bDebugWrongItemNearestCustomer;

	DebugRatingDelta = 0;
	DebugGiveItem = ERestaurantItem::None;
	bDebugLogSlotLocations = false;
	bDebugLogGaze = false;
	bDebugAddFive = false;
	bDebugSubtractTwentyFive = false;
	bDebugGiveRandomItem = false;
	bDebugGiveItemWithFlyout = false;
	bDebugClearSelectedSlot = false;
	bDebugSelectNextSlot = false;
	bDebugToggleNearestOrder = false;
	bDebugDamageNearestCustomer = false;
	bDebugServeNearestCustomer = false;
	bDebugWrongItemNearestCustomer = false;

#if !UE_BUILD_SHIPPING
	if (bToggleOrder)
	{
		APawn* Pawn = AttachedPawn.Get();
		if (ACustomer* Customer = FindNearestCustomer(/*bMustBeGazeable*/ true))
		{
			// 走正式的凝視介面：ian 的 ACustomer 會廣播 OnOrderExpanded → UCustomerUIComponent 顯示點單
			if (Customer->IsOrderExpanded())
			{
				IRestaurantGazeTarget::Execute_OnGazeEnd(Customer, Pawn);
			}
			else
			{
				IRestaurantGazeTarget::Execute_OnGazeTriggered(Customer, Pawn);
			}
			UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: %s table %d order %s"), *Customer->GetName(), Customer->GetTableNumber(),
				Customer->IsOrderExpanded() ? TEXT("expanded") : TEXT("collapsed"));
		}
		else
		{
			UE_LOG(LogRestaurantUI, Warning, TEXT("HUD debug: no seated customer waiting for food"));
		}
	}

	if (bDamageCustomer)
	{
		if (ACustomer* Customer = FindNearestCustomer(/*bMustBeGazeable*/ false))
		{
			UGameplayStatics::ApplyDamage(Customer, 25.f, nullptr, this, nullptr);
			UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: ApplyDamage(25) to %s, health now %.0f"), *Customer->GetName(), Customer->GetHealth());
		}
		else
		{
			UE_LOG(LogRestaurantUI, Warning, TEXT("HUD debug: no customer to damage"));
		}
	}

	if (bServeCustomer || bWrongItemCustomer)
	{
		// 跟 ian 的 restaurant.Serve / restaurant.WrongItem 一樣直接呼叫 ACustomer::ReceiveItem
		if (ACustomer* Customer = FindNearestCustomer(/*bMustBeGazeable*/ true))
		{
			const ERestaurantItem Dish = Customer->GetOrderedDish();
			if (bServeCustomer)
			{
				const bool bWantsCoffee = Customer->WantsCoffee();
				Customer->ReceiveItem(Dish);
				if (bWantsCoffee && IsValid(Customer) && !Customer->IsLeaving() && !Customer->IsEating())
				{
					Customer->ReceiveItem(ERestaurantItem::Coffee);
				}
				UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: served %s%s to %s"), *UItemNameLibrary::GetItemCodeName(Dish),
					bWantsCoffee ? TEXT(" + Coffee") : TEXT(""), *Customer->GetName());
			}
			else
			{
				const ERestaurantItem Wrong = Dish == ERestaurantItem::Salad ? ERestaurantItem::EggFriedRice : ERestaurantItem::Salad;
				Customer->ReceiveItem(Wrong);
				UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: gave wrong item %s to %s (ordered %s)"), *UItemNameLibrary::GetItemCodeName(Wrong),
					*Customer->GetName(), *UItemNameLibrary::GetItemCodeName(Dish));
			}
		}
		else
		{
			UE_LOG(LogRestaurantUI, Warning, TEXT("HUD debug: no seated customer waiting for food"));
		}
	}

	if (bLogGaze)
	{
		URestaurantGazeComponent* Gaze = GetPlayerGaze();
		UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: gaze target %s, progress %.2f, text \"%s\", ring %.0f cm away, core reticle %s"),
			Gaze ? *GetNameSafe(Gaze->GetGazeTarget()) : TEXT("(no gaze component)"),
			Gaze ? Gaze->GetGazeProgress() : 0.f,
			Gaze ? *Gaze->GetGazeText().ToString() : TEXT(""),
			GazeRingDistance,
			Gaze ? (Gaze->bShowReticle ? TEXT("visible") : TEXT("hidden")) : TEXT("-"));
	}

	if (bClearSelected || bSelectNext)
	{
		if (URestaurantInventoryComponent* Inventory = GetPlayerInventory())
		{
			if (bClearSelected)
			{
				const ERestaurantItem Taken = Inventory->TakeItemAt(Inventory->GetSelectedSlot());
				UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: cleared slot %d (%s)"), Inventory->GetSelectedSlot() + 1, *UItemNameLibrary::GetItemCodeName(Taken));
			}
			if (bSelectNext)
			{
				Inventory->SelectNextSlot();
			}
		}
	}

	if (RatingDelta != 0)
	{
		if (ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this))
		{
			const int32 Before = GameMode->GetRating();
			GameMode->AddRating(RatingDelta); // 走正式的路徑：GameMode -> OnRatingChanged -> 評分條
			UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: AddRating(%+d), rating %d -> %d"), RatingDelta, Before, GameMode->GetRating());
		}
		else
		{
			UE_LOG(LogRestaurantUI, Warning, TEXT("HUD debug: no ARestaurantGameMode, AddRating(%+d) ignored"), RatingDelta);
		}
	}

	if (GiveItem != ERestaurantItem::None)
	{
		URestaurantInventoryComponent* Inventory = GetPlayerInventory();
		const bool bAdded = Inventory && Inventory->AddItem(GiveItem); // 走正式的路徑：AddItem -> OnInventoryChanged -> 物品欄
		UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: AddItem(%s) %s"), *UItemNameLibrary::GetItemCodeName(GiveItem),
			bAdded ? TEXT("ok") : (Inventory ? TEXT("failed (inventory full)") : TEXT("failed (no inventory)")));
	}

	if (bGiveWithFlyout)
	{
		// 跟冰箱一樣的順序：先 AddItem，再生成飛入動畫，同一幀呼叫 ExpectItemFlyout
		const ERestaurantItem Item = static_cast<ERestaurantItem>(FMath::RandRange(1, static_cast<int32>(ERestaurantItem::CleanBowl)));
		URestaurantInventoryComponent* Inventory = GetPlayerInventory();
		UCameraComponent* Camera = AttachedCamera.Get();
		if (DebugFlyoutItem != ERestaurantItem::None)
		{
			NotifyItemFlyoutLanded(this, DebugFlyoutItem); // 上一個還沒飛到：先讓它到
			DebugFlyoutItem = ERestaurantItem::None;
		}
		if (Inventory && Camera && Inventory->AddItem(Item))
		{
			const FVector From = Camera->GetComponentLocation() + Camera->GetForwardVector() * 120.f + Camera->GetRightVector() * 40.f;
			ExpectItemFlyout(this, Item);
			if (const AItemFlyout* Flyout = AItemFlyout::Spawn(this, Item, From, AttachedPawn.Get()))
			{
				DebugFlyoutItem = Item;
				DebugFlyoutLandIn = Flyout->PopDuration + Flyout->HoldDuration + Flyout->FlyDuration;
			}
			else
			{
				NotifyItemFlyoutLanded(this, Item); // 這個物品沒有模型，不會飛
			}
			UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: AddItem(%s) with flyout, lands in %.2f s"), *UItemNameLibrary::GetItemCodeName(Item), DebugFlyoutLandIn);
		}
		else
		{
			UE_LOG(LogRestaurantUI, Warning, TEXT("HUD debug: give item with flyout failed (no inventory/camera, or inventory full)"));
		}
	}

	if (bLogSlots)
	{
		const UInventoryBarWidget* Widget = GetInventoryWidget();
		const int32 Count = Widget ? Widget->GetSlotCount() : 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: inventory slot %d at %s"), Index + 1, *GetInventorySlotWorldLocation(Index).ToCompactString());
		}
		// 檢查左右沒有反：從相機看，第 1 格要在最後一格的左邊
		UCameraComponent* Camera = AttachedCamera.Get();
		if (Camera && Count > 1)
		{
			const FVector FirstToLast = GetInventorySlotWorldLocation(Count - 1) - GetInventorySlotWorldLocation(0);
			const float Right = FVector::DotProduct(FirstToLast, Camera->GetRightVector());
			UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: slot 1 -> slot %d is %.1f cm to the camera's right (%s), panel %.0f cm from camera, below the view (VR): %s"),
				Count, Right, Right > 0.f ? TEXT("OK") : TEXT("MIRRORED"),
				FVector::Distance(Camera->GetComponentLocation(), InventoryPanel->GetComponentLocation()),
				bInventoryBelowView ? TEXT("yes") : TEXT("no"));
		}
	}
#endif
}

ACustomer* ARestaurantHUDActor::FindNearestCustomer(bool bMustBeGazeable) const
{
	UCameraComponent* Camera = AttachedCamera.Get();
	const FVector From = Camera ? Camera->GetComponentLocation() : GetActorLocation();
	ACustomer* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<ACustomer> It(GetWorld()); It; ++It)
	{
		ACustomer* Customer = *It;
		if (!IsValid(Customer) || Customer->IsDead() || Customer->IsLeaving())
		{
			continue;
		}
		if (bMustBeGazeable && !Customer->IsWaitingForFood())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(From, Customer->GetActorLocation());
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Customer;
		}
	}
	return Best;
}
