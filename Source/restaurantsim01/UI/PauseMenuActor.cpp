#include "UI/PauseMenuActor.h"

#include "UI/PauseMenuWidget.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Systems/RestaurantLevelSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "RestaurantPauseMenu"

namespace PauseMenuActor
{
	// 打開時眼睛看到的點要落在資訊列（像素 Y 約 150），不是按鈕：選單中心要比眼睛低多少（像素）
	constexpr float GazePixelY = 150.f;
	constexpr float InfoRefreshInterval = 0.25f;
	constexpr float ButtonDepth = 1.f; // 凝視按鈕的盒子比畫面往前凸幾 cm（厚度的一半）
}

ARestaurantPauseMenuActor::ARestaurantPauseMenuActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	PrimaryActorTick.bTickEvenWhenPaused = true; // alex 的凝視元件暫停中只認勾了這個的 Actor
	SetCanBeDamaged(false);
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Panel = CreateDefaultSubobject<UWidgetComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(Panel);
	Panel->SetWidgetClass(UPauseMenuWidget::StaticClass());
	Panel->SetDrawSize(UPauseMenuWidget::DesignSize);
	Panel->SetTranslucentSortPriority(110); // 畫在其他 HUD 上面

	const TCHAR* Names[UPauseMenuWidget::ButtonCount] = { TEXT("ResumeButton"), TEXT("RestartButton"), TEXT("QuitButton") };
	for (int32 Index = 0; Index < UPauseMenuWidget::ButtonCount; ++Index)
	{
		URestaurantGazeButtonComponent* Button = CreateDefaultSubobject<URestaurantGazeButtonComponent>(Names[Index]);
		Button->SetupAttachment(Root);
		Button->PrimaryComponentTick.bTickEvenWhenPaused = true;
		Buttons.Add(Button);
	}
}

void ARestaurantPauseMenuActor::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* NoDepth = FRestaurantUIStyle::GetNoDepthWidgetMaterial())
	{
		Panel->SetMaterial(0, NoDepth); // 前面有東西也看得到
	}

	const FText Labels[UPauseMenuWidget::ButtonCount] = {
		LOCTEXT("GazeResume", "繼續"), LOCTEXT("GazeRestart", "重新開始"), LOCTEXT("GazeQuit", "離開遊戲") };
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		URestaurantGazeButtonComponent* Button = Buttons[Index];
		Button->GiveItem = ERestaurantItem::None;
		Button->GazeText = Labels[Index]; // 凝視進度圈下方的提示文字
		Button->DwellTime = Index == 0 ? ResumeDwellTime : DangerousDwellTime;
	}
	Buttons[0]->OnGazeTriggeredEvent.AddUniqueDynamic(this, &ARestaurantPauseMenuActor::HandleResume);
	Buttons[1]->OnGazeTriggeredEvent.AddUniqueDynamic(this, &ARestaurantPauseMenuActor::HandleRestart);
	Buttons[2]->OnGazeTriggeredEvent.AddUniqueDynamic(this, &ARestaurantPauseMenuActor::HandleQuit);

	if (UPauseMenuWidget* Widget = GetMenuWidget())
	{
		for (int32 Index = 0; Index < Buttons.Num(); ++Index)
		{
			const float Seconds = Buttons[Index]->DwellTime;
			Widget->SetButtonHint(Index, FText::Format(LOCTEXT("ButtonHint", "看 {0} 秒"),
				FText::AsNumber(Seconds, &FNumberFormattingOptions::DefaultNoGrouping())));
		}
	}

	CloseMenu();
	TryBindGameMode();
}

void ARestaurantPauseMenuActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
	{
		GameMode->OnPauseChanged.RemoveDynamic(this, &ARestaurantPauseMenuActor::HandlePauseChanged);
	}
	Super::EndPlay(EndPlayReason);
}

bool ARestaurantPauseMenuActor::TryBindGameMode()
{
	if (BoundGameMode.IsValid())
	{
		return true;
	}
	ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this);
	if (!GameMode)
	{
		return false;
	}
	GameMode->OnPauseChanged.AddUniqueDynamic(this, &ARestaurantPauseMenuActor::HandlePauseChanged);
	BoundGameMode = GameMode;
	UE_LOG(LogRestaurantUI, Log, TEXT("PauseMenu: bound to %s"), *GameMode->GetName());

	if (GameMode->IsRestaurantPaused())
	{
		OpenMenu();
	}
	return true;
}

UPauseMenuWidget* ARestaurantPauseMenuActor::GetMenuWidget() const
{
	return Panel ? Cast<UPauseMenuWidget>(Panel->GetUserWidgetObject()) : nullptr;
}

void ARestaurantPauseMenuActor::HandlePauseChanged(bool bPaused)
{
	if (bPaused)
	{
		OpenMenu();
	}
	else
	{
		CloseMenu();
	}
}

void ARestaurantPauseMenuActor::OpenMenu()
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	FVector Eye;
	FRotator View;
	if (Camera)
	{
		Eye = Camera->GetComponentLocation();
		View = Camera->GetComponentRotation();
	}
	else if (APlayerCameraManager* Manager = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Eye = Manager->GetCameraLocation();
		View = Manager->GetCameraRotation();
	}
	else
	{
		UE_LOG(LogRestaurantUI, Warning, TEXT("PauseMenu: no player camera, menu not shown"));
		return;
	}

	// 只看水平方向：選單在眼睛高度的正前方，不會因為低頭按選單鍵就跑到地上
	FVector Forward = View.Vector();
	Forward.Z = 0.f;
	if (!Forward.Normalize())
	{
		Forward = FVector::ForwardVector;
	}

	// 前方有牆：放近一點（並等比例縮小，看起來一樣大），按鈕才不會被牆擋住而選不到
	float Distance = MenuDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantPauseMenu), false, Pawn);
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Forward * MenuDistance, ECC_Visibility, Params))
	{
		Distance = FMath::Max(Hit.Distance - 15.f, MinMenuDistance);
	}
	const float DistanceRatio = Distance / FMath::Max(MenuDistance, 1.f);
	const float Scale = MenuWorldWidth / UPauseMenuWidget::DesignSize.X * DistanceRatio; // cm / 像素

	// 選單中心比眼睛低一點，讓視線落在資訊列上
	const float DropCm = (UPauseMenuWidget::DesignSize.Y * 0.5f - PauseMenuActor::GazePixelY) * Scale;
	SetActorLocationAndRotation(Eye + Forward * Distance - FVector::UpVector * DropCm, (-Forward).Rotation());

	Panel->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(Scale)));
	LayoutButtons(Scale);

	bOpen = true;
	bLeaving = false;
	SetActorHiddenInGame(false);
	Panel->SetVisibility(true);
	SetButtonsEnabled(true);
	InfoTimer = 0.f;
	UpdateInfo();
	if (UPauseMenuWidget* Widget = GetMenuWidget())
	{
		Widget->PlayOpen();
	}
	Panel->RequestRedraw();

	UE_LOG(LogRestaurantUI, Log, TEXT("PauseMenu: opened %.0f cm in front of the player%s"),
		Distance, Distance < MenuDistance ? TEXT(" (moved closer: wall ahead)") : TEXT(""));
}

void ARestaurantPauseMenuActor::CloseMenu()
{
	const bool bWasOpen = bOpen;
	bOpen = false;
	SetButtonsEnabled(false);
	Panel->SetVisibility(false);
	SetActorHiddenInGame(true);
	if (bWasOpen)
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("PauseMenu: closed"));
	}
}

void ARestaurantPauseMenuActor::SetButtonsEnabled(bool bEnabled)
{
	for (URestaurantGazeButtonComponent* Button : Buttons)
	{
		Button->bGazeEnabled = bEnabled;
		// 收起時連碰撞都關掉：不會擋到遊戲中的凝視、右手光線
		Button->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

void ARestaurantPauseMenuActor::LayoutButtons(float Scale)
{
	// UWidgetComponent 的換算（跟 ARestaurantHUDActor::GetInventorySlotWorldLocation 一樣）：
	//   本地 Y = Pivot.X * 寬 - 像素 X；本地 Z = Pivot.Y * 高 - 像素 Y（Panel 在 Root 原點、沒有旋轉）
	const FVector2D Size = UPauseMenuWidget::DesignSize;
	const FVector2D Pivot = Panel->GetPivot();
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const FVector2D Pixel = UPauseMenuWidget::GetButtonCenter(Index);
		const FVector Local(PauseMenuActor::ButtonDepth, (Pivot.X * Size.X - Pixel.X) * Scale, (Pivot.Y * Size.Y - Pixel.Y) * Scale);
		Buttons[Index]->SetRelativeLocationAndRotation(Local, FRotator::ZeroRotator);
		Buttons[Index]->SetBoxExtent(FVector(PauseMenuActor::ButtonDepth,
			UPauseMenuWidget::ButtonSize.X * 0.5f * Scale, UPauseMenuWidget::ButtonSize.Y * 0.5f * Scale));
	}
}

FVector ARestaurantPauseMenuActor::GetButtonWorldLocation(int32 Index) const
{
	return Buttons.IsValidIndex(Index) ? Buttons[Index]->GetComponentLocation() : GetActorLocation();
}

void ARestaurantPauseMenuActor::UpdateInfo()
{
	UPauseMenuWidget* Widget = GetMenuWidget();
	if (!Widget)
	{
		return;
	}
	const ARestaurantGameMode* GameMode = BoundGameMode.Get();
	const URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>();
	const int32 Rating = GameMode ? GameMode->GetRating() : 0;
	const float Remaining = Level && Level->IsPlaying() ? Level->GetRemainingTime() : -1.f;
	const int32 Served = Level ? Level->GetServedCount() : 0;
	Widget->SetInfo(Rating, Remaining, Served);
}

void ARestaurantPauseMenuActor::UpdateGazeHighlight()
{
	UPauseMenuWidget* Widget = GetMenuWidget();
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	URestaurantGazeComponent* Gaze = Pawn ? Pawn->FindComponentByClass<URestaurantGazeComponent>() : nullptr;
	if (!Widget)
	{
		return;
	}

	int32 Hovered = INDEX_NONE;
	float Progress = 0.f;
	if (Gaze)
	{
		const UObject* Target = Gaze->GetGazeTarget();
		for (int32 Index = 0; Index < Buttons.Num(); ++Index)
		{
			if (Target == Buttons[Index])
			{
				Hovered = Index;
				Progress = Gaze->GetGazeProgress();
				break;
			}
		}
	}
	Widget->SetGazeState(Hovered, Progress);
}

void ARestaurantPauseMenuActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!BoundGameMode.IsValid())
	{
		TryBindGameMode();
	}

	ApplyDebugActions();

	if (!bOpen)
	{
		return;
	}

	InfoTimer -= DeltaSeconds;
	if (InfoTimer <= 0.f)
	{
		InfoTimer = PauseMenuActor::InfoRefreshInterval;
		UpdateInfo();
	}
	UpdateGazeHighlight();

	if (UPauseMenuWidget* Widget = GetMenuWidget(); Widget && Widget->TickMenu(DeltaSeconds))
	{
		Panel->RequestRedraw();
	}
}

void ARestaurantPauseMenuActor::HandleResume(APawn* Viewer)
{
	if (!bOpen || bLeaving)
	{
		return;
	}
	UE_LOG(LogRestaurantUI, Log, TEXT("PauseMenu: Resume"));
	if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
	{
		GameMode->SetRestaurantPaused(false); // → OnPauseChanged(false) → CloseMenu
	}
	else
	{
		CloseMenu();
	}
}

void ARestaurantPauseMenuActor::HandleRestart(APawn* Viewer)
{
	if (!bOpen || bLeaving)
	{
		return;
	}
	bLeaving = true;
	SetButtonsEnabled(false);
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, /*bRemovePrefixString*/ true);
	UE_LOG(LogRestaurantUI, Log, TEXT("PauseMenu: Restart -> OpenLevel %s"), *LevelName);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

void ARestaurantPauseMenuActor::HandleQuit(APawn* Viewer)
{
	if (!bOpen || bLeaving)
	{
		return;
	}
	bLeaving = true;
	SetButtonsEnabled(false);
	UE_LOG(LogRestaurantUI, Log, TEXT("PauseMenu: Quit"));
	UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
}

void ARestaurantPauseMenuActor::ApplyDebugActions()
{
	const bool bPause = bDebugPause;
	const bool bPressResume = bDebugPressResume;
	bDebugPause = false;
	bDebugPressResume = false;

#if !UE_BUILD_SHIPPING
	if (bPause)
	{
		if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
		{
			GameMode->SetRestaurantPaused(true); // 走正式的路徑：GameMode → OnPauseChanged → OpenMenu
		}
	}
	if (bPressResume && bOpen)
	{
		IRestaurantGazeTarget::Execute_OnGazeTriggered(Buttons[0], UGameplayStatics::GetPlayerPawn(this, 0));
	}
#endif
}

#undef LOCTEXT_NAMESPACE
