#include "UI/StartMenuActor.h"

#include "UI/StartMenuWidget.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Systems/CustomerSpawner.h"
#include "Systems/RestaurantLevelSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "RestaurantStartMenu"

namespace StartMenuActor
{
	// 打開時視線落在操作說明的中間（像素 Y 250），不是按鈕，避免一打開就誤選；也讓下緣不蓋到手上的物品欄
	constexpr float GazePixelY = 250.f;
	constexpr float ButtonDepth = 1.f;
	// 關卡多久沒開始就放棄（場景裡沒有 CustomerSpawner、也不是 ian 的關卡）
	constexpr float GiveUpTime = 3.f;

	TAutoConsoleVariable<int32> CVarStartMenu(
		TEXT("restaurant.ui.StartMenu"), 1,
		TEXT("kuoyc：進地圖時顯示開始選單（1 = 顯示，0 = 直接開始營業，測試用）"),
		ECVF_Default);
}

const TCHAR* ARestaurantStartMenuActor::SkipStartMenuOption = TEXT("SkipStartMenu");

void ARestaurantStartMenuActor::RestartLevel(const UObject* WorldContext)
{
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(WorldContext, /*bRemovePrefixString*/ true);
	UE_LOG(LogRestaurantUI, Log, TEXT("Restart -> OpenLevel %s?%s"), *LevelName, SkipStartMenuOption);
	UGameplayStatics::OpenLevel(WorldContext, FName(*LevelName), /*bAbsolute*/ true, SkipStartMenuOption);
}

ARestaurantStartMenuActor::ARestaurantStartMenuActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	PrimaryActorTick.bTickEvenWhenPaused = true; // 暫停中要能顯示、被凝視（alex 的凝視元件暫停中只認勾了這個的 Actor）
	SetCanBeDamaged(false);
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Panel = CreateDefaultSubobject<UWidgetComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(Panel);
	Panel->SetWidgetClass(UStartMenuWidget::StaticClass());
	Panel->SetDrawSize(UStartMenuWidget::DesignSize);
	Panel->SetTranslucentSortPriority(111);

	const TCHAR* Names[UStartMenuWidget::ButtonCount] = { TEXT("StartButton"), TEXT("QuitButton") };
	for (int32 Index = 0; Index < UStartMenuWidget::ButtonCount; ++Index)
	{
		URestaurantGazeButtonComponent* Button = CreateDefaultSubobject<URestaurantGazeButtonComponent>(Names[Index]);
		Button->SetupAttachment(Root);
		Button->PrimaryComponentTick.bTickEvenWhenPaused = true;
		Buttons.Add(Button);
	}
}

void ARestaurantStartMenuActor::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* NoDepth = FRestaurantUIStyle::GetNoDepthWidgetMaterial())
	{
		Panel->SetMaterial(0, NoDepth);
	}

	const FText Labels[UStartMenuWidget::ButtonCount] = { LOCTEXT("GazeStart", "開始營業"), LOCTEXT("GazeQuit", "離開遊戲") };
	const float Dwell[UStartMenuWidget::ButtonCount] = { StartDwellTime, QuitDwellTime };
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		Buttons[Index]->GiveItem = ERestaurantItem::None;
		Buttons[Index]->GazeText = Labels[Index];
		Buttons[Index]->DwellTime = Dwell[Index];
	}
	Buttons[0]->OnGazeTriggeredEvent.AddUniqueDynamic(this, &ARestaurantStartMenuActor::HandleStart);
	Buttons[1]->OnGazeTriggeredEvent.AddUniqueDynamic(this, &ARestaurantStartMenuActor::HandleQuit);

	if (UStartMenuWidget* Widget = GetMenuWidget())
	{
		for (int32 Index = 0; Index < Buttons.Num(); ++Index)
		{
			Widget->SetButtonHint(Index, FText::Format(LOCTEXT("ButtonHint", "看 {0} 秒或按扳機"),
				FText::AsNumber(Buttons[Index]->DwellTime, &FNumberFormattingOptions::DefaultNoGrouping())));
		}
	}

	SetButtonsEnabled(false);
	Panel->SetVisibility(false);
	SetActorHiddenInGame(true);
	TryBindGameMode();
}

void ARestaurantStartMenuActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
	{
		GameMode->OnPauseChanged.RemoveDynamic(this, &ARestaurantStartMenuActor::HandlePauseChanged);
	}
	Super::EndPlay(EndPlayReason);
}

bool ARestaurantStartMenuActor::TryBindGameMode()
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
	GameMode->OnPauseChanged.AddUniqueDynamic(this, &ARestaurantStartMenuActor::HandlePauseChanged);
	BoundGameMode = GameMode;
	return true;
}

UStartMenuWidget* ARestaurantStartMenuActor::GetMenuWidget() const
{
	return Panel ? Cast<UStartMenuWidget>(Panel->GetUserWidgetObject()) : nullptr;
}

void ARestaurantStartMenuActor::UpdateWaitingForLevel(float DeltaSeconds)
{
	ARestaurantGameMode* GameMode = BoundGameMode.Get();
	URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>();
	WaitTime += DeltaSeconds;
	if (!GameMode || !Level)
	{
		if (WaitTime >= StartMenuActor::GiveUpTime)
		{
			State = EState::Done;
			UE_LOG(LogRestaurantUI, Log, TEXT("StartMenu: no restaurant game mode / level, not shown"));
		}
		return;
	}

	// 這次不用開始選單：重新開始、再玩一次，或測試時關掉
	const bool bSkipOption = UGameplayStatics::HasOption(GameMode->OptionsString, SkipStartMenuOption);
	if (bSkipOption || StartMenuActor::CVarStartMenu.GetValueOnGameThread() == 0)
	{
		State = EState::Done;
		UE_LOG(LogRestaurantUI, Log, TEXT("StartMenu: skipped (%s)"),
			bSkipOption ? TEXT("restart") : TEXT("restaurant.ui.StartMenu 0"));
		return;
	}

	const ERestaurantLevelState LevelState = Level->GetLevelState();
	if (LevelState == ERestaurantLevelState::Playing)
	{
		// ian 的 Spawner 已經開始了：暫停，等玩家按開始（狀態要先設好，暫停選單才知道不要打開）
		State = EState::Pending;
		ShowTimer = ShowDelay;
		bPausedForMenu = GameMode->SetRestaurantPaused(true);
		if (!bPausedForMenu)
		{
			State = EState::Done;
			UE_LOG(LogRestaurantUI, Warning, TEXT("StartMenu: could not pause the game, not shown"));
			return;
		}
		UE_LOG(LogRestaurantUI, Log, TEXT("StartMenu: level running, paused until the player starts"));
		return;
	}

	if (LevelState == ERestaurantLevelState::NotStarted)
	{
		// ian 加了「不要自動開始」（#22）的情況：場景裡有 Spawner 但關卡還沒開始 → 按下開始才 StartLevel
		bool bHasSpawner = false;
		for (TActorIterator<ACustomerSpawner> It(GetWorld()); It; ++It)
		{
			bHasSpawner = true;
			break;
		}
		if (bHasSpawner && WaitTime >= 0.2f)
		{
			State = EState::Pending;
			ShowTimer = ShowDelay;
			bPausedForMenu = false;
			UE_LOG(LogRestaurantUI, Log, TEXT("StartMenu: level not started yet, StartLevel when the player starts"));
			return;
		}
		if (WaitTime >= StartMenuActor::GiveUpTime)
		{
			State = EState::Done;
			UE_LOG(LogRestaurantUI, Log, TEXT("StartMenu: no level started (no CustomerSpawner), not shown"));
		}
		return;
	}

	// 已經打烊或結束（不太可能在開場發生）：不顯示
	State = EState::Done;
}

bool ARestaurantStartMenuActor::PlaceInFrontOfPlayer()
{
	FRestaurantUIStyle::FFloatingMenuPlacement Placement;
	if (!FRestaurantUIStyle::ComputeFloatingMenuPlacement(this, this, UStartMenuWidget::DesignSize, MenuWorldWidth,
		MenuDistance, MinMenuDistance, StartMenuActor::GazePixelY, Placement))
	{
		return false;
	}
	SetActorTransform(Placement.ActorTransform);
	Panel->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(Placement.Scale)));
	LayoutButtons(Placement.Scale);
	UE_LOG(LogRestaurantUI, Log, TEXT("StartMenu: placed %.0f cm in front of the player%s"),
		Placement.Distance, Placement.bMovedCloser ? TEXT(" (moved closer: wall ahead)") : TEXT(""));
	return true;
}

void ARestaurantStartMenuActor::ShowMenu()
{
	if (!PlaceInFrontOfPlayer())
	{
		return; // 還找不到玩家相機：下一幀再試
	}
	State = EState::Open;
	OutOfViewTime = 0.f;
	SetActorHiddenInGame(false);
	Panel->SetVisibility(true);
	SetButtonsEnabled(true);
	if (UStartMenuWidget* Widget = GetMenuWidget())
	{
		if (const URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>())
		{
			Widget->SetLevelDuration(Level->LevelDuration);
		}
		Widget->PlayOpen();
	}
	Panel->RequestRedraw();
}

void ARestaurantStartMenuActor::FinishStart(const TCHAR* Reason)
{
	if (State != EState::Pending && State != EState::Open)
	{
		return;
	}
	State = EState::Done;
	SetButtonsEnabled(false);
	Panel->SetVisibility(false);
	SetActorHiddenInGame(true);

	ARestaurantGameMode* GameMode = BoundGameMode.Get();
	if (bPausedForMenu && GameMode && GameMode->IsRestaurantPaused())
	{
		bResumingByMenu = true;
		GameMode->SetRestaurantPaused(false);
		bResumingByMenu = false;
	}
	bPausedForMenu = false;

	URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>();
	if (Level && Level->GetLevelState() == ERestaurantLevelState::NotStarted)
	{
		Level->StartLevel();
	}
	UE_LOG(LogRestaurantUI, Log, TEXT("StartMenu: started (%s)"), Reason);
}

void ARestaurantStartMenuActor::HandlePauseChanged(bool bPaused)
{
	// 開始選單開著時按了選單鍵（取消暫停）：當成開始
	if (!bPaused && !bResumingByMenu && bPausedForMenu && IsMenuOpen())
	{
		bPausedForMenu = false; // 已經不是暫停了，FinishStart 不用再取消暫停
		FinishStart(TEXT("menu key"));
	}
}

void ARestaurantStartMenuActor::HandleStart(APawn* Viewer)
{
	if (State != EState::Open || bLeaving)
	{
		return;
	}
	FinishStart(TEXT("gaze"));
}

void ARestaurantStartMenuActor::HandleQuit(APawn* Viewer)
{
	if (State != EState::Open || bLeaving)
	{
		return;
	}
	bLeaving = true;
	SetButtonsEnabled(false);
	UE_LOG(LogRestaurantUI, Log, TEXT("StartMenu: Quit"));
	UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
}

void ARestaurantStartMenuActor::SetButtonsEnabled(bool bEnabled)
{
	for (URestaurantGazeButtonComponent* Button : Buttons)
	{
		Button->bGazeEnabled = bEnabled;
		Button->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

void ARestaurantStartMenuActor::LayoutButtons(float Scale)
{
	// 跟 ARestaurantPauseMenuActor::LayoutButtons 一樣：本地 Y = Pivot.X * 寬 - 像素 X；本地 Z = Pivot.Y * 高 - 像素 Y
	const FVector2D Size = UStartMenuWidget::DesignSize;
	const FVector2D Pivot = Panel->GetPivot();
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const FVector2D Pixel = UStartMenuWidget::GetButtonCenter(Index);
		const FVector Local(StartMenuActor::ButtonDepth, (Pivot.X * Size.X - Pixel.X) * Scale, (Pivot.Y * Size.Y - Pixel.Y) * Scale);
		Buttons[Index]->SetRelativeLocationAndRotation(Local, FRotator::ZeroRotator);
		Buttons[Index]->SetBoxExtent(FVector(StartMenuActor::ButtonDepth,
			UStartMenuWidget::ButtonSize.X * 0.5f * Scale, UStartMenuWidget::ButtonSize.Y * 0.5f * Scale));
	}
}

void ARestaurantStartMenuActor::UpdateGazeHighlight()
{
	UStartMenuWidget* Widget = GetMenuWidget();
	if (!Widget)
	{
		return;
	}
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	URestaurantGazeComponent* Gaze = Pawn ? Pawn->FindComponentByClass<URestaurantGazeComponent>() : nullptr;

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

void ARestaurantStartMenuActor::UpdateRecenter(float DeltaSeconds)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		return;
	}
	const FVector ToMenu = (GetActorLocation() - Camera->GetComponentLocation()).GetSafeNormal();
	if (FVector::DotProduct(ToMenu, Camera->GetForwardVector()) >= FMath::Cos(FMath::DegreesToRadians(RecenterAngle)))
	{
		OutOfViewTime = 0.f;
		return;
	}
	OutOfViewTime += DeltaSeconds;
	if (OutOfViewTime >= RecenterDelay)
	{
		OutOfViewTime = 0.f;
		PlaceInFrontOfPlayer();
		Panel->RequestRedraw();
	}
}

void ARestaurantStartMenuActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!BoundGameMode.IsValid())
	{
		TryBindGameMode();
	}
	ApplyDebugActions();

	switch (State)
	{
	case EState::WaitingForLevel:
		UpdateWaitingForLevel(DeltaSeconds);
		break;

	case EState::Pending:
		ShowTimer -= DeltaSeconds;
		if (ShowTimer <= 0.f)
		{
			ShowMenu();
		}
		break;

	case EState::Open:
		UpdateGazeHighlight();
		if (!bLeaving)
		{
			UpdateRecenter(DeltaSeconds);
		}
		if (UStartMenuWidget* Widget = GetMenuWidget(); Widget && Widget->TickMenu(DeltaSeconds))
		{
			Panel->RequestRedraw();
		}
		break;

	default:
		break;
	}
}

void ARestaurantStartMenuActor::ApplyDebugActions()
{
	const bool bPressStart = bDebugPressStart;
	bDebugPressStart = false;

#if !UE_BUILD_SHIPPING
	if (bPressStart && State == EState::Open)
	{
		IRestaurantGazeTarget::Execute_OnGazeTriggered(Buttons[0], UGameplayStatics::GetPlayerPawn(this, 0));
	}
#endif
}

#undef LOCTEXT_NAMESPACE
