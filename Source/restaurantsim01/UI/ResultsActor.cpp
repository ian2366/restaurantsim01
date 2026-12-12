#include "UI/ResultsActor.h"

#include "UI/RestaurantUIStyle.h"
#include "UI/StartMenuActor.h"
#include "UI/Audio/RestaurantAudioSubsystem.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Systems/RestaurantLevelSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "RestaurantResults"

namespace ResultsActor
{
	// 打開時視線落在統計的前幾行（像素 Y 230），不是按鈕，避免一打開就誤選；
	// 也讓整個畫面往上一點，下緣不會蓋到手上的物品欄（鏡頭下方約 20°）
	constexpr float GazePixelY = 260.f;
	constexpr float ButtonDepth = 1.f;
}

ARestaurantResultsActor::ARestaurantResultsActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	SetCanBeDamaged(false);
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Panel = CreateDefaultSubobject<UWidgetComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(Panel);
	Panel->SetWidgetClass(UResultsWidget::StaticClass());
	Panel->SetDrawSize(UResultsWidget::DesignSize);
	Panel->SetTranslucentSortPriority(112); // 畫在 HUD、暫停選單上面

	const TCHAR* Names[UResultsWidget::ButtonCount] = { TEXT("PlayAgainButton"), TEXT("QuitButton") };
	for (int32 Index = 0; Index < UResultsWidget::ButtonCount; ++Index)
	{
		URestaurantGazeButtonComponent* Button = CreateDefaultSubobject<URestaurantGazeButtonComponent>(Names[Index]);
		Button->SetupAttachment(Root);
		Button->PrimaryComponentTick.bTickEvenWhenPaused = true;
		Buttons.Add(Button);
	}
}

void ARestaurantResultsActor::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* NoDepth = FRestaurantUIStyle::GetNoDepthWidgetMaterial())
	{
		Panel->SetMaterial(0, NoDepth); // 前面有客人、桌子也看得到
	}

	const FText Labels[UResultsWidget::ButtonCount] = { LOCTEXT("GazeAgain", "再玩一次"), LOCTEXT("GazeQuit", "離開遊戲") };
	const float Dwell[UResultsWidget::ButtonCount] = { PlayAgainDwellTime, QuitDwellTime };
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		Buttons[Index]->GiveItem = ERestaurantItem::None;
		Buttons[Index]->GazeText = Labels[Index];
		Buttons[Index]->DwellTime = Dwell[Index];
	}
	Buttons[0]->OnGazeTriggeredEvent.AddUniqueDynamic(this, &ARestaurantResultsActor::HandlePlayAgain);
	Buttons[1]->OnGazeTriggeredEvent.AddUniqueDynamic(this, &ARestaurantResultsActor::HandleQuit);

	if (UResultsWidget* Widget = GetResultsWidget())
	{
		for (int32 Index = 0; Index < Buttons.Num(); ++Index)
		{
			Widget->SetButtonHint(Index, FText::Format(LOCTEXT("ButtonHint", "看 {0} 秒或按扳機"),
				FText::AsNumber(Buttons[Index]->DwellTime, &FNumberFormattingOptions::DefaultNoGrouping())));
		}
	}

	HideResults();
	TryBindLevel();
}

void ARestaurantResultsActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (URestaurantLevelSubsystem* Level = BoundLevel.Get())
	{
		Level->OnLevelEnded.RemoveDynamic(this, &ARestaurantResultsActor::HandleLevelEnded);
	}
	Super::EndPlay(EndPlayReason);
}

bool ARestaurantResultsActor::TryBindLevel()
{
	if (BoundLevel.IsValid())
	{
		return true;
	}
	URestaurantLevelSubsystem* Level = GetWorld() ? GetWorld()->GetSubsystem<URestaurantLevelSubsystem>() : nullptr;
	if (!Level)
	{
		return false;
	}
	Level->OnLevelEnded.AddUniqueDynamic(this, &ARestaurantResultsActor::HandleLevelEnded);
	BoundLevel = Level;
	UE_LOG(LogRestaurantUI, Log, TEXT("Results: bound to OnLevelEnded"));
	return true;
}

UResultsWidget* ARestaurantResultsActor::GetResultsWidget() const
{
	return Panel ? Cast<UResultsWidget>(Panel->GetUserWidgetObject()) : nullptr;
}

FRestaurantResultsData ARestaurantResultsActor::GatherResults(bool bCleared) const
{
	FRestaurantResultsData Data;
	Data.bCleared = bCleared;
	if (const URestaurantLevelSubsystem* Level = BoundLevel.Get())
	{
		Data.Rating = FMath::Max(Level->GetRating(), 0);
		Data.ServedCount = Level->GetServedCount();
		Data.RanOutCount = Level->GetRanOutCount();
		Data.WrongItemCount = Level->GetWrongItemCount();
		Data.KilledCount = Level->GetKilledCount();
		Data.ElapsedSeconds = Level->GetElapsedTime();
	}
	Data.Stars = ComputeStars(Data.ServedCount, bCleared, Data.ServedToNextStar);
	Data.Ending = ComputeEnding(bCleared, Data.KilledCount);
	return Data;
}

ERestaurantEnding ARestaurantResultsActor::ComputeEnding(bool bCleared, int32 KilledCount) const
{
	if (!bCleared)
	{
		return ERestaurantEnding::Failed;
	}
	if (KilledCount >= LegendKills)
	{
		return ERestaurantEnding::Legend;
	}
	if (KilledCount >= PoliceKills)
	{
		return ERestaurantEnding::Police;
	}
	if (KilledCount >= VillainKills)
	{
		return ERestaurantEnding::Villain;
	}
	return ERestaurantEnding::Cleared;
}

ERestaurantEnding ARestaurantResultsActor::GetCurrentEnding(bool bCleared) const
{
	const URestaurantLevelSubsystem* Level = BoundLevel.Get();
	return ComputeEnding(bCleared, Level ? Level->GetKilledCount() : 0);
}

int32 ARestaurantResultsActor::ComputeStars(int32 ServedCount, bool bCleared, int32& OutServedToNext) const
{
	OutServedToNext = 0;
	if (!bCleared)
	{
		return 0;
	}
	const int32 Thresholds[UResultsWidget::MaxStars] = { OneStarServed, TwoStarServed, ThreeStarServed };
	int32 Stars = 0;
	for (int32 Index = 0; Index < UResultsWidget::MaxStars; ++Index)
	{
		if (ServedCount >= Thresholds[Index])
		{
			Stars = Index + 1;
		}
		else
		{
			OutServedToNext = Thresholds[Index] - ServedCount;
			break;
		}
	}
	return Stars;
}

void ARestaurantResultsActor::HandleLevelEnded(ERestaurantLevelState Result)
{
	const bool bCleared = Result == ERestaurantLevelState::Cleared;
	ShowResults(GatherResults(bCleared));
}

void ARestaurantResultsActor::ShowResults(const FRestaurantResultsData& Data)
{
	if (ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this))
	{
		// 暫停選單開著的話先收起（例如失敗剛好發生在暫停前一刻）
		if (GameMode->IsRestaurantPaused())
		{
			GameMode->SetRestaurantPaused(false);
		}
		// 看配方的畫面也收起來（#31）：GameMode 只知道評分扣到 0，不知道時間到、提早過關
		GameMode->SetRecipeVisible(false);
	}

	if (!PlaceInFrontOfPlayer())
	{
		UE_LOG(LogRestaurantUI, Warning, TEXT("Results: no player camera, results not shown"));
		return;
	}

	bOpen = true;
	bLeaving = false;
	OutOfViewTime = 0.f;
	SetActorHiddenInGame(false);
	Panel->SetVisibility(true);
	SetButtonsEnabled(true);
	if (UResultsWidget* Widget = GetResultsWidget())
	{
		Widget->ShowResults(Data);
	}
	Panel->RequestRedraw();

	UE_LOG(LogRestaurantUI, Log, TEXT("Results: %s (%s), rating %d, served %d, ran out %d, wrong %d, killed %d, time %.0f s, stars %d (next +%d)"),
		Data.bCleared ? TEXT("CLEARED") : TEXT("FAILED"),
		*StaticEnum<ERestaurantEnding>()->GetNameStringByValue(static_cast<int64>(Data.Ending)), Data.Rating, Data.ServedCount, Data.RanOutCount,
		Data.WrongItemCount, Data.KilledCount, Data.ElapsedSeconds, Data.Stars, Data.ServedToNextStar);
}

bool ARestaurantResultsActor::PlaceInFrontOfPlayer()
{
	FRestaurantUIStyle::FFloatingMenuPlacement Placement;
	if (!FRestaurantUIStyle::ComputeFloatingMenuPlacement(this, this, UResultsWidget::DesignSize, MenuWorldWidth,
		MenuDistance, MinMenuDistance, ResultsActor::GazePixelY, Placement))
	{
		return false;
	}
	SetActorTransform(Placement.ActorTransform);
	Panel->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(Placement.Scale)));
	LayoutButtons(Placement.Scale);
	UE_LOG(LogRestaurantUI, Log, TEXT("Results: placed %.0f cm in front of the player%s"),
		Placement.Distance, Placement.bMovedCloser ? TEXT(" (moved closer: wall ahead)") : TEXT(""));
	return true;
}

void ARestaurantResultsActor::HideResults()
{
	bOpen = false;
	SetButtonsEnabled(false);
	Panel->SetVisibility(false);
	SetActorHiddenInGame(true);
}

void ARestaurantResultsActor::SetButtonsEnabled(bool bEnabled)
{
	for (URestaurantGazeButtonComponent* Button : Buttons)
	{
		Button->bGazeEnabled = bEnabled;
		Button->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

void ARestaurantResultsActor::LayoutButtons(float Scale)
{
	// 跟 ARestaurantPauseMenuActor::LayoutButtons 一樣：本地 Y = Pivot.X * 寬 - 像素 X；本地 Z = Pivot.Y * 高 - 像素 Y
	const FVector2D Size = UResultsWidget::DesignSize;
	const FVector2D Pivot = Panel->GetPivot();
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		const FVector2D Pixel = UResultsWidget::GetButtonCenter(Index);
		const FVector Local(ResultsActor::ButtonDepth, (Pivot.X * Size.X - Pixel.X) * Scale, (Pivot.Y * Size.Y - Pixel.Y) * Scale);
		Buttons[Index]->SetRelativeLocationAndRotation(Local, FRotator::ZeroRotator);
		Buttons[Index]->SetBoxExtent(FVector(ResultsActor::ButtonDepth,
			UResultsWidget::ButtonSize.X * 0.5f * Scale, UResultsWidget::ButtonSize.Y * 0.5f * Scale));
	}
}

void ARestaurantResultsActor::UpdateGazeHighlight()
{
	UResultsWidget* Widget = GetResultsWidget();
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

void ARestaurantResultsActor::UpdateRecenter(float DeltaSeconds)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		return;
	}
	const FVector ToMenu = (GetActorLocation() - Camera->GetComponentLocation()).GetSafeNormal();
	const float CosAngle = FVector::DotProduct(ToMenu, Camera->GetForwardVector());
	if (CosAngle >= FMath::Cos(FMath::DegreesToRadians(RecenterAngle)))
	{
		OutOfViewTime = 0.f;
		return;
	}
	OutOfViewTime += DeltaSeconds;
	if (OutOfViewTime >= RecenterDelay)
	{
		OutOfViewTime = 0.f;
		PlaceInFrontOfPlayer(); // 轉頭或走開太久：重新擺到面前，不會找不到結算畫面
		Panel->RequestRedraw();
	}
}

void ARestaurantResultsActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!BoundLevel.IsValid())
	{
		TryBindLevel();
	}
	ApplyDebugActions();

	if (!bOpen)
	{
		return;
	}
	UpdateGazeHighlight();
	if (!bLeaving)
	{
		UpdateRecenter(DeltaSeconds);
	}
	if (UResultsWidget* Widget = GetResultsWidget(); Widget && Widget->TickResults(DeltaSeconds))
	{
		Panel->RequestRedraw();
	}
}

void ARestaurantResultsActor::HandlePlayAgain(APawn* Viewer)
{
	if (!bOpen || bLeaving)
	{
		return;
	}
	bLeaving = true;
	SetButtonsEnabled(false);
	UE_LOG(LogRestaurantUI, Log, TEXT("Results: Play again"));
	ARestaurantStartMenuActor::RestartLevel(this); // 跳過開始選單，直接開始
}

void ARestaurantResultsActor::HandleQuit(APawn* Viewer)
{
	if (!bOpen || bLeaving)
	{
		return;
	}
	bLeaving = true;
	SetButtonsEnabled(false);
	UE_LOG(LogRestaurantUI, Log, TEXT("Results: Quit"));
	UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
}

void ARestaurantResultsActor::ApplyDebugActions()
{
	const bool bCleared = bDebugPreviewCleared;
	const bool bFailed = bDebugPreviewFailed;
	const bool bHide = bDebugHide;
	const bool bEndSoon = bDebugEndLevelSoon;
	bDebugPreviewCleared = false;
	bDebugPreviewFailed = false;
	bDebugHide = false;
	bDebugEndLevelSoon = false;

#if !UE_BUILD_SHIPPING
	if (bCleared || bFailed)
	{
		FRestaurantResultsData Data = GatherResults(bCleared);
		if (DebugPreviewKilledCount >= 0)
		{
			Data.KilledCount = DebugPreviewKilledCount;
			Data.Ending = ComputeEnding(bCleared, Data.KilledCount);
		}
		ShowResults(Data);
		if (URestaurantAudioSubsystem* Audio = GetWorld()->GetSubsystem<URestaurantAudioSubsystem>())
		{
			Audio->PlayEndingCue(Data.Ending); // 預覽也播結局音效
		}
	}
	if (bHide && bOpen)
	{
		HideResults();
		UE_LOG(LogRestaurantUI, Log, TEXT("Results: hidden (debug)"));
	}
	if (bEndSoon)
	{
		if (URestaurantLevelSubsystem* Level = BoundLevel.Get(); Level && Level->IsPlaying())
		{
			Level->SetRemainingTime(3.f);
			UE_LOG(LogRestaurantUI, Log, TEXT("Results debug: level time set to 3 s"));
		}
		else
		{
			UE_LOG(LogRestaurantUI, Warning, TEXT("Results debug: level is not playing"));
		}
	}
#endif
}

#undef LOCTEXT_NAMESPACE
