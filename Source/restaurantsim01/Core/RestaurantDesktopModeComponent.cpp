#include "Core/RestaurantDesktopModeComponent.h"

#include "Camera/CameraComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantInteractable.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantPointerComponent.h"
#include "Core/RestaurantPunchComponent.h"
#include "Core/RestaurantTypes.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "IHeadMountedDisplay.h"
#include "IXRTrackingSystem.h"
#include "Kismet/GameplayStatics.h"
#include "StereoRendering.h"
#include "UObject/UnrealType.h"

namespace
{
	// 畫面左上角訊息的 key（每幀覆蓋同一行，不會一直往下長）
	constexpr uint64 HelpMessageKey = 0x52455354'00000001ull;
	constexpr uint64 HoverMessageKey = 0x52455354'00000002ull;
	constexpr uint64 InventoryMessageKey = 0x52455354'00000003ull;
	constexpr uint64 PunchMessageKey = 0x52455354'00000004ull;
	constexpr uint64 GazeMessageKey = 0x52455354'00000005ull;

	// 電腦上沒辦法把手伸出去，光線至少要這麼長（公分）；餐廳 15m 寬，10m 夠從走道指到每張桌子
	constexpr float DesktopMinPointerDistance = 1000.f;
	// 準心往前找多遠，用來提示「指到了但太遠」（公分）
	constexpr float CrosshairDistance = 2000.f;

	/** 命中的 Actor 或它的 Attach Parent 有實作互動介面就回傳那個（跟光線元件的判斷一樣） */
	AActor* FindDesktopInteractable(AActor* Actor)
	{
		for (AActor* It = Actor; It; It = It->GetAttachParentActor())
		{
			if (It->GetClass()->ImplementsInterface(URestaurantInteractable::StaticClass()))
			{
				return It;
			}
		}
		return nullptr;
	}

	FString GetItemName(ERestaurantItem Item)
	{
		if (Item == ERestaurantItem::None)
		{
			return TEXT("（空）");
		}
		return StaticEnum<ERestaurantItem>()->GetDisplayNameTextByValue(static_cast<int64>(Item)).ToString();
	}
}

URestaurantDesktopModeComponent::URestaurantDesktopModeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	PrimaryComponentTick.bTickEvenWhenPaused = true; // 暫停中還能轉視角，才能凝視暫停選單
}

bool URestaurantDesktopModeComponent::IsVRActive()
{
	return GEngine && GEngine->StereoRenderingDevice.IsValid() && GEngine->StereoRenderingDevice->IsStereoEnabled();
}

bool URestaurantDesktopModeComponent::IsHMDConnected()
{
	if (!GEngine || !GEngine->XRSystem.IsValid())
	{
		return false;
	}
	IHeadMountedDisplay* HMD = GEngine->XRSystem->GetHMDDevice();
	return HMD && HMD->IsHMDConnected();
}

void URestaurantDesktopModeComponent::BeginPlay()
{
	Super::BeginPlay();

	// 有頭盔就什麼都不做
	if (IsVRActive())
	{
		SetComponentTickEnabled(false);
	}
}

APlayerController* URestaurantDesktopModeComponent::GetPlayerController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	return (PC && PC->IsLocalController()) ? PC : nullptr;
}

FRotator URestaurantDesktopModeComponent::GetViewRotation() const
{
	return FRotator(Pitch, Yaw, 0.f);
}

bool URestaurantDesktopModeComponent::TryActivate(float DeltaTime)
{
	AActor* Owner = GetOwner();
	APlayerController* PC = GetPlayerController();
	if (!Owner || !PC)
	{
		return false; // 還沒被 Controller 控制，下一幀再試
	}
	if (IsVRActive())
	{
		SetComponentTickEnabled(false); // VR Preview 可能比 BeginPlay 晚開啟立體畫面
		return false;
	}

	// 打包版（bStartInVR）：頭盔有接，但 SteamVR 還沒開始顯示 → 先等，不要第一幀就進電腦模式（#19）
	// 編輯器的一般 Play 不等：頭盔插著也是想用鍵盤測；VR Preview 晚開啟由 TickComponent 的退出處理
	if (!GetWorld()->IsPlayInEditor() && IsHMDConnected() && HmdWaitElapsed < HmdStartupWaitSeconds)
	{
		if (HmdWaitElapsed == 0.f)
		{
			UE_LOG(LogTemp, Log, TEXT("RestaurantDesktopMode: HMD connected but not displaying yet, waiting up to %.0fs"), HmdStartupWaitSeconds);
		}
		HmdWaitElapsed += FMath::Max(DeltaTime, KINDA_SMALL_NUMBER);
		return false;
	}
	if (HmdWaitElapsed > 0.f)
	{
		UE_LOG(LogTemp, Warning, TEXT("RestaurantDesktopMode: HMD connected but stereo never started after %.1fs, using desktop mode"), HmdWaitElapsed);
	}

	Camera = Owner->FindComponentByClass<UCameraComponent>();
	Pointer = Owner->FindComponentByClass<URestaurantPointerComponent>();
	Inventory = Owner->FindComponentByClass<URestaurantInventoryComponent>();
	if (!Camera)
	{
		UE_LOG(LogTemp, Warning, TEXT("RestaurantDesktopMode: %s has no camera, desktop mode disabled"), *Owner->GetName());
		SetComponentTickEnabled(false);
		return false;
	}

	// 記下原本的狀態，之後頭盔開始顯示時才能還原（Deactivate）
	SavedCameraRelative = Camera->GetRelativeTransform();
	if (Pointer)
	{
		SavedPointerParent = Pointer->GetAttachParent();
		SavedPointerSocket = Pointer->GetAttachSocketName();
		SavedPointerRelative = Pointer->GetRelativeTransform();
		bSavedShowBeam = Pointer->bShowBeam;
		SavedPointerMaxDistance = Pointer->MaxDistance;
	}

	// 沒有頭盔時相機停在地板附近：往下找地面，把相機抬到眼睛高度
	const FVector CameraLocation = Camera->GetComponentLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantDesktopFloor), false, Owner);
	FHitResult FloorHit;
	const bool bFoundFloor = GetWorld()->LineTraceSingleByChannel(FloorHit,
		CameraLocation + FVector(0.f, 0.f, 100.f), CameraLocation - FVector(0.f, 0.f, 1000.f), ECC_Visibility, Params);
	const float FloorZ = bFoundFloor ? FloorHit.ImpactPoint.Z : Owner->GetActorLocation().Z;
	Camera->SetWorldLocation(FVector(CameraLocation.X, CameraLocation.Y, FloorZ + EyeHeight));

	Yaw = Owner->GetActorRotation().Yaw;
	Pitch = 0.f;

	// 暫停時引擎預設不更新相機（VR 會自動更新，電腦沒有），這樣暫停中滑鼠轉視角畫面不會動
	// （這個屬性是 protected、沒有 setter，藍圖可寫，所以用反射設定）
	if (FBoolProperty* FullTickWhenPaused = FindFProperty<FBoolProperty>(APlayerController::StaticClass(), TEXT("bShouldPerformFullTickWhenPaused")))
	{
		bSavedFullTickWhenPaused = FullTickWhenPaused->GetPropertyValue_InContainer(PC);
		FullTickWhenPaused->SetPropertyValue_InContainer(PC, true);
	}

	// 光線改從相機（畫面正中央）射出；從眼睛射出的光線看不到，所以隱藏，改畫準心
	if (Pointer)
	{
		Pointer->AttachToComponent(Camera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		Pointer->bShowBeam = false;
		Pointer->MaxDistance = FMath::Max(Pointer->MaxDistance, DesktopMinPointerDistance);
	}

	PC->SetInputMode(FInputModeGameOnly());
	PC->bShowMouseCursor = false;

	UE_LOG(LogTemp, Log, TEXT("RestaurantDesktopMode: no HMD, desktop test mode on (camera %s, floor %.0f)"),
		*Camera->GetName(), FloorZ);
	return true;
}

void URestaurantDesktopModeComponent::Deactivate()
{
	bActive = false;
	SetComponentTickEnabled(false);

	// 相機：還原相對位置（之後由頭盔追蹤每幀覆蓋）
	if (Camera)
	{
		Camera->SetRelativeTransform(SavedCameraRelative);
	}

	// 光線：掛回原本的手、重新顯示、距離還原
	if (Pointer)
	{
		if (USceneComponent* Parent = SavedPointerParent.Get())
		{
			Pointer->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, SavedPointerSocket);
		}
		Pointer->SetRelativeTransform(SavedPointerRelative);
		Pointer->bShowBeam = bSavedShowBeam;
		Pointer->MaxDistance = SavedPointerMaxDistance;
	}

	if (APlayerController* PC = GetPlayerController())
	{
		if (FBoolProperty* FullTickWhenPaused = FindFProperty<FBoolProperty>(APlayerController::StaticClass(), TEXT("bShouldPerformFullTickWhenPaused")))
		{
			FullTickWhenPaused->SetPropertyValue_InContainer(PC, bSavedFullTickWhenPaused);
		}
	}

	// 清掉畫面左上角的電腦模式提示（頭盔裡看得到）
	if (GEngine)
	{
		for (const uint64 Key : { HelpMessageKey, HoverMessageKey, InventoryMessageKey, PunchMessageKey, GazeMessageKey })
		{
			GEngine->RemoveOnScreenDebugMessage(Key);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("RestaurantDesktopMode: HMD started displaying, desktop test mode off (camera and pointer restored)"));
}

void URestaurantDesktopModeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 已經進了電腦模式，頭盔才開始顯示（SteamVR 晚開、VR Preview 晚開立體畫面）→ 退出（#19）
	if (bActive && IsVRActive())
	{
		Deactivate();
		return;
	}

	if (!bActive)
	{
		bActive = TryActivate(DeltaTime);
		if (!bActive)
		{
			return;
		}
	}

	APlayerController* PC = GetPlayerController();
	if (!PC || !Camera)
	{
		return;
	}

	UpdateLook(PC);
	if (GetWorld()->IsPaused())
	{
		// 暫停中：只能轉視角（凝視暫停選單），不能走路、出拳、切物品欄
		if (bShowHelpText && GEngine)
		{
			GEngine->AddOnScreenDebugMessage(HelpMessageKey, 0.f, FColor::Yellow,
				TEXT("[電腦測試模式] 暫停中｜M 繼續｜滑鼠 轉視角｜選單按鈕：盯著看或準心對準按 E"));
		}
		return;
	}
	UpdateMove(PC, DeltaTime);
	UpdateKeys(PC);
	DrawHud();
}

void URestaurantDesktopModeComponent::UpdateLook(APlayerController* PC)
{
	float DeltaX = 0.f;
	float DeltaY = 0.f;
	PC->GetInputMouseDelta(DeltaX, DeltaY);

	Yaw += DeltaX * MouseSensitivity;
	Pitch = FMath::Clamp(Pitch + DeltaY * MouseSensitivity, -85.f, 85.f);

	const FRotator ViewRotation = GetViewRotation();
	PC->SetControlRotation(ViewRotation);
	if (!Camera->bUsePawnControlRotation)
	{
		Camera->SetWorldRotation(ViewRotation);
	}
}

void URestaurantDesktopModeComponent::UpdateMove(APlayerController* PC, float DeltaTime)
{
	const float Forward = (PC->IsInputKeyDown(EKeys::W) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::S) ? 1.f : 0.f);
	const float Right = (PC->IsInputKeyDown(EKeys::D) ? 1.f : 0.f) - (PC->IsInputKeyDown(EKeys::A) ? 1.f : 0.f);
	if (Forward == 0.f && Right == 0.f)
	{
		return;
	}

	const FRotator YawOnly(0.f, Yaw, 0.f);
	const FVector Direction = (FRotationMatrix(YawOnly).GetUnitAxis(EAxis::X) * Forward
		+ FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y) * Right).GetSafeNormal();
	const float Speed = WalkSpeed * (PC->IsInputKeyDown(EKeys::LeftShift) ? RunMultiplier : 1.f);
	const FVector Delta = Direction * Speed * DeltaTime;

	// 用一個膠囊代表身體（腳到腰），撞到櫃台、牆、客人就停；斜著撞會沿著牆滑
	const FVector Eye = Camera->GetComponentLocation();
	const FVector Body(Eye.X, Eye.Y, Eye.Z - EyeHeight + 55.f);
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(BodyRadius, 45.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantDesktopMove), false, GetOwner());

	auto CanMove = [&](const FVector& Step)
	{
		FHitResult Hit;
		return !GetWorld()->SweepSingleByChannel(Hit, Body, Body + Step, FQuat::Identity, ECC_Pawn, Shape, Params);
	};

	if (CanMove(Delta))
	{
		GetOwner()->AddActorWorldOffset(Delta);
	}
	else if (CanMove(FVector(Delta.X, 0.f, 0.f)))
	{
		GetOwner()->AddActorWorldOffset(FVector(Delta.X, 0.f, 0.f));
	}
	else if (CanMove(FVector(0.f, Delta.Y, 0.f)))
	{
		GetOwner()->AddActorWorldOffset(FVector(0.f, Delta.Y, 0.f));
	}
}

void URestaurantDesktopModeComponent::UpdateKeys(APlayerController* PC)
{
	// E / Tab / Q / R / M 已經由 URestaurantPlayerInputComponent 處理（光線現在在相機上，E 就能互動）
	if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		Punch();
	}

	if (Inventory)
	{
		const FKey SlotKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
		for (int32 i = 0; i < UE_ARRAY_COUNT(SlotKeys); ++i)
		{
			if (PC->WasInputKeyJustPressed(SlotKeys[i]))
			{
				Inventory->SetSelectedSlot(i);
			}
		}
	}
}

void URestaurantDesktopModeComponent::Punch()
{
	AActor* Owner = GetOwner();
	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + GetViewRotation().Vector() * PunchRange;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantDesktopPunch), false, Owner);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return;
	}

	APawn* Target = Cast<APawn>(Hit.GetActor());
	if (!Target || Target == Owner)
	{
		return;
	}

	// 傷害跟 VR 揮拳一樣（讀手上揮拳元件的設定，沒有的話用企劃的 25）
	const URestaurantPunchComponent* PunchComp = Owner->FindComponentByClass<URestaurantPunchComponent>();
	const float Damage = PunchComp ? PunchComp->Damage : 25.f;
	UGameplayStatics::ApplyDamage(Target, Damage, GetPlayerController(), Owner, UDamageType::StaticClass());

	if (bShowHelpText && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(PunchMessageKey, 1.5f, FColor::Red,
			FString::Printf(TEXT("出拳：%s -%.0f"), *Target->GetActorNameOrLabel(), Damage));
	}
}

void URestaurantDesktopModeComponent::DrawHud() const
{
	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + GetViewRotation().Vector() * CrosshairDistance;

	// 指著的可互動物件所在的 Actor（凝視按鈕是元件，顯示它的 Owner，例如冰箱）
	AActor* Hovered = Pointer ? Pointer->GetHoveredTargetActor() : nullptr;

	// 準心往前打遠一點：指到可互動的東西、但超過光線長度，就提示「太遠」
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantDesktopCrosshair), false, GetOwner());
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
	AActor* TooFar = nullptr;
	if (!Hovered && bHit && Pointer && Hit.Distance > Pointer->MaxDistance)
	{
		TooFar = FindDesktopInteractable(Hit.GetActor());
	}

#if ENABLE_DRAW_DEBUG
	// 準心：畫在打到的位置（看起來就在畫面正中央）。綠 = 可以互動、橘 = 太遠、白 = 沒東西
	const FVector Point = bHit ? Hit.ImpactPoint : Start + GetViewRotation().Vector() * 200.f;
	const FColor Color = Hovered ? FColor::Green : (TooFar ? FColor::Orange : FColor::White);
	DrawDebugPoint(GetWorld(), Point, 8.f, Color, false, -1.f, SDPG_Foreground);
#endif

	if (!bShowHelpText || !GEngine)
	{
		return;
	}

	GEngine->AddOnScreenDebugMessage(HelpMessageKey, 0.f, FColor::Cyan,
		TEXT("[電腦測試模式] 滑鼠 轉視角｜WASD 走路（Shift 快跑）｜E 互動｜左鍵 出拳｜1～5 / Tab / Q 物品欄｜R 配方｜M 暫停"));

	const ERestaurantItem Held = Inventory ? Inventory->GetSelectedItem() : ERestaurantItem::None;
	FString HoverText = TEXT("指著：（沒有可互動的東西）");
	FColor HoverColor = Hovered ? FColor::Green : FColor::White;
	if (TooFar)
	{
		HoverText = FString::Printf(TEXT("指著：%s　太遠了（%.1f m，光線只有 %.1f m），走近一點"),
			*TooFar->GetActorNameOrLabel(), Hit.Distance / 100.f, Pointer->MaxDistance / 100.f);
		HoverColor = FColor::Orange;
	}
	else if (Hovered)
	{
		const FText Action = Pointer->GetHoveredInteractionText(Held);
		HoverText = FString::Printf(TEXT("指著：%s　按 E → %s"), *Hovered->GetActorNameOrLabel(),
			Action.IsEmpty() ? TEXT("（不能互動）") : *Action.ToString());
	}
	GEngine->AddOnScreenDebugMessage(HoverMessageKey, 0.f, HoverColor, HoverText);

	// 凝視：看著不動約 1 秒就觸發（跟戴頭盔一樣）
	if (const URestaurantGazeComponent* Gaze = GetOwner()->FindComponentByClass<URestaurantGazeComponent>())
	{
		FString GazeLine = TEXT("凝視：（沒有）");
		if (const AActor* GazeActor = Gaze->GetGazeTargetActor())
		{
			const FText GazeText = Gaze->GetGazeText();
			GazeLine = FString::Printf(TEXT("凝視：%s%s%s　%.0f%%"), *GazeActor->GetActorNameOrLabel(),
				GazeText.IsEmpty() ? TEXT("") : TEXT(" → "), *GazeText.ToString(), Gaze->GetGazeProgress() * 100.f);
		}
		GEngine->AddOnScreenDebugMessage(GazeMessageKey, 0.f, Gaze->GetGazeTarget() ? FColor::Green : FColor::White, GazeLine);
	}

	if (Inventory)
	{
		FString SlotsText = TEXT("物品欄：");
		const TArray<ERestaurantItem> Slots = Inventory->GetSlots();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			const bool bSelected = (i == Inventory->GetSelectedSlot());
			SlotsText += FString::Printf(TEXT("%s%d.%s%s　"), bSelected ? TEXT("【") : TEXT(""), i + 1,
				*GetItemName(Slots[i]), bSelected ? TEXT("】") : TEXT(""));
		}
		GEngine->AddOnScreenDebugMessage(InventoryMessageKey, 0.f, FColor::Yellow, SlotsText);
	}
}
