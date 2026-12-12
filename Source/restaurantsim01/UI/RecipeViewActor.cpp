#include "UI/RecipeViewActor.h"

#include "UI/RecipeViewWidget.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantPointerComponent.h"
#include "Systems/RestaurantLevelSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "RestaurantRecipeView"

namespace RecipeViewActor
{
	// 打開時視線落在配方第 2 列附近（像素 Y 420）。100 cm 寬時下緣在眼睛下方約 13°，
	// 電腦模式畫面下方的物品欄（約 20°）不會被蓋住；按鈕在最下面，不會一打開就誤選
	constexpr float GazePixelY = 420.f;
	constexpr float ButtonDepth = 1.f; // 凝視按鈕的盒子比畫面往前凸幾 cm（厚度的一半）
}

ARestaurantRecipeViewActor::ARestaurantRecipeViewActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	// 不用 Tick Even When Paused：暫停時 GameMode 會先把配方畫面關掉，暫停中也打不開
	SetCanBeDamaged(false);
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Panel = CreateDefaultSubobject<UWidgetComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(Panel);
	Panel->SetWidgetClass(URecipeViewWidget::StaticClass());
	Panel->SetDrawSize(URecipeViewWidget::DesignSize);
	Panel->SetTranslucentSortPriority(105); // 在 HUD 上面、暫停選單（110）和結算畫面（112）下面

	CloseButton = CreateDefaultSubobject<URestaurantGazeButtonComponent>(TEXT("CloseButton"));
	CloseButton->SetupAttachment(Root);
}

void ARestaurantRecipeViewActor::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* NoDepth = FRestaurantUIStyle::GetNoDepthWidgetMaterial())
	{
		Panel->SetMaterial(0, NoDepth); // 前面有櫃台、客人也看得到
	}

	CloseButton->GiveItem = ERestaurantItem::None;
	CloseButton->GazeText = LOCTEXT("GazeClose", "關閉配方");
	CloseButton->DwellTime = CloseDwellTime;
	CloseButton->OnGazeTriggeredEvent.AddUniqueDynamic(this, &ARestaurantRecipeViewActor::HandleClose);

	if (URecipeViewWidget* Widget = GetViewWidget())
	{
		Widget->SetCloseHint(FText::Format(LOCTEXT("CloseHint", "看 {0} 秒或按扳機"),
			FText::AsNumber(CloseButton->DwellTime, &FNumberFormattingOptions::DefaultNoGrouping())));
	}

	CloseView();
	TryBindGameMode();
	TryBindLevel();
}

void ARestaurantRecipeViewActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
	{
		GameMode->OnRecipeVisibilityChanged.RemoveDynamic(this, &ARestaurantRecipeViewActor::HandleRecipeVisibilityChanged);
	}
	if (URestaurantLevelSubsystem* Level = BoundLevel.Get())
	{
		Level->OnLevelEnded.RemoveDynamic(this, &ARestaurantRecipeViewActor::HandleLevelEnded);
	}
	Super::EndPlay(EndPlayReason);
}

bool ARestaurantRecipeViewActor::TryBindGameMode()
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
	GameMode->OnRecipeVisibilityChanged.AddUniqueDynamic(this, &ARestaurantRecipeViewActor::HandleRecipeVisibilityChanged);
	BoundGameMode = GameMode;
	UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: bound to %s"), *GameMode->GetName());

	if (GameMode->IsRecipeVisible())
	{
		HandleRecipeVisibilityChanged(true); // 綁定前就已經按了看配方鍵
	}
	return true;
}

bool ARestaurantRecipeViewActor::TryBindLevel()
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
	Level->OnLevelEnded.AddUniqueDynamic(this, &ARestaurantRecipeViewActor::HandleLevelEnded);
	BoundLevel = Level;
	return true;
}

bool ARestaurantRecipeViewActor::IsLevelEnded() const
{
	if (bLevelEnded)
	{
		return true;
	}
	const URestaurantLevelSubsystem* Level = BoundLevel.Get();
	const ERestaurantLevelState State = Level ? Level->GetLevelState() : ERestaurantLevelState::NotStarted;
	return State == ERestaurantLevelState::Cleared || State == ERestaurantLevelState::Failed;
}

URecipeViewWidget* ARestaurantRecipeViewActor::GetViewWidget() const
{
	return Panel ? Cast<URecipeViewWidget>(Panel->GetUserWidgetObject()) : nullptr;
}

void ARestaurantRecipeViewActor::HandleRecipeVisibilityChanged(bool bVisible)
{
	if (!bVisible)
	{
		bHideNextTick = false;
		CloseView();
		return;
	}

	// 關卡已經結束（結算畫面在顯示）：不打開。GameMode 不知道 ian 的關卡結束，所以要叫它關回去；
	// 下一個 Tick 才叫：現在還在 OnRecipeVisibilityChanged(true) 廣播中，馬上關的話其他綁定的人會先收到 false 再收到 true
	if (IsLevelEnded())
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: level already ended, recipe not shown"));
		bHideNextTick = true;
		return;
	}

	// 找不到玩家相機（只有沒有玩家的自動測試世界會這樣）時不顯示，但不去改 GameMode 的狀態，免得影響別人的測試
	OpenView();
}

void ARestaurantRecipeViewActor::HandleLevelEnded(ERestaurantLevelState Result)
{
	bLevelEnded = true;
	if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
	{
		GameMode->SetRecipeVisible(false); // → OnRecipeVisibilityChanged(false) → CloseView
	}
	CloseView();
}

void ARestaurantRecipeViewActor::OpenView()
{
	if (!PlaceInFrontOfPlayer())
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: no player camera, recipe not shown"));
		return;
	}

	bOpen = true;
	OutOfViewTime = 0.f;
	SetActorHiddenInGame(false);
	Panel->SetVisibility(true);
	SetButtonEnabled(true);
	if (URecipeViewWidget* Widget = GetViewWidget())
	{
		Widget->PlayOpen();
	}
	Panel->RequestRedraw();
	UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: opened"));
}

void ARestaurantRecipeViewActor::CloseView()
{
	const bool bWasOpen = bOpen;
	bOpen = false;
	OutOfViewTime = 0.f;
	SetButtonEnabled(false);
	Panel->SetVisibility(false);
	SetActorHiddenInGame(true);
	if (bWasOpen)
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: closed"));
	}
}

bool ARestaurantRecipeViewActor::PlaceInFrontOfPlayer()
{
	FRestaurantUIStyle::FFloatingMenuPlacement Placement;
	if (!FRestaurantUIStyle::ComputeFloatingMenuPlacement(this, this, URecipeViewWidget::DesignSize, MenuWorldWidth,
		MenuDistance, MinMenuDistance, RecipeViewActor::GazePixelY, Placement))
	{
		return false;
	}
	SetActorTransform(Placement.ActorTransform);
	Panel->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(Placement.Scale)));
	LayoutButton(Placement.Scale);
	UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: placed %.0f cm in front of the player%s"),
		Placement.Distance, Placement.bMovedCloser ? TEXT(" (moved closer: wall ahead)") : TEXT(""));
	return true;
}

void ARestaurantRecipeViewActor::SetButtonEnabled(bool bEnabled)
{
	CloseButton->bGazeEnabled = bEnabled;
	// 收起時連碰撞都關掉：不會擋到遊戲中的凝視、右手光線
	CloseButton->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void ARestaurantRecipeViewActor::LayoutButton(float Scale)
{
	// 跟 ARestaurantPauseMenuActor::LayoutButtons 一樣：本地 Y = Pivot.X * 寬 - 像素 X；本地 Z = Pivot.Y * 高 - 像素 Y
	const FVector2D Size = URecipeViewWidget::DesignSize;
	const FVector2D Pivot = Panel->GetPivot();
	const FVector2D Pixel = URecipeViewWidget::GetCloseButtonCenter();
	const FVector Local(RecipeViewActor::ButtonDepth, (Pivot.X * Size.X - Pixel.X) * Scale, (Pivot.Y * Size.Y - Pixel.Y) * Scale);
	CloseButton->SetRelativeLocationAndRotation(Local, FRotator::ZeroRotator);
	CloseButton->SetBoxExtent(FVector(RecipeViewActor::ButtonDepth,
		URecipeViewWidget::CloseButtonSize.X * 0.5f * Scale, URecipeViewWidget::CloseButtonSize.Y * 0.5f * Scale));
}

void ARestaurantRecipeViewActor::UpdateButtonHighlight()
{
	URecipeViewWidget* Widget = GetViewWidget();
	if (!Widget)
	{
		return;
	}
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const URestaurantGazeComponent* Gaze = Pawn ? Pawn->FindComponentByClass<URestaurantGazeComponent>() : nullptr;
	const URestaurantPointerComponent* Pointer = Pawn ? Pawn->FindComponentByClass<URestaurantPointerComponent>() : nullptr;

	const bool bGazing = Gaze && Gaze->GetGazeTarget() == CloseButton;
	const bool bPointing = Pointer && Pointer->GetHoveredTarget() == CloseButton;
	Widget->SetCloseState(bGazing || bPointing, bGazing ? Gaze->GetGazeProgress() : 0.f);
}

void ARestaurantRecipeViewActor::UpdateRecenter(float DeltaSeconds)
{
	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		return;
	}
	const FVector Offset = GetActorLocation() - Camera->GetComponentLocation();
	const float CosAngle = FVector::DotProduct(Offset.GetSafeNormal(), Camera->GetForwardVector());
	const bool bInView = CosAngle >= FMath::Cos(FMath::DegreesToRadians(RecenterAngle));
	const bool bNearEnough = Offset.SizeSquared() <= FMath::Square(RecenterMaxDistance);
	if (bInView && bNearEnough)
	{
		OutOfViewTime = 0.f;
		return;
	}
	OutOfViewTime += DeltaSeconds;
	if (OutOfViewTime >= RecenterDelay)
	{
		OutOfViewTime = 0.f;
		PlaceInFrontOfPlayer(); // 轉頭去拿食材、走到別的工作台或往後退：重新擺到面前
		Panel->RequestRedraw();
	}
}

void ARestaurantRecipeViewActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!BoundGameMode.IsValid())
	{
		TryBindGameMode();
	}
	if (!BoundLevel.IsValid())
	{
		TryBindLevel();
	}

	ApplyDebugActions();

	if (bHideNextTick)
	{
		bHideNextTick = false;
		if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
		{
			GameMode->SetRecipeVisible(false);
		}
		CloseView();
	}

	if (!bOpen)
	{
		return;
	}

	UpdateButtonHighlight();
	if (bRecenterWhenOutOfView)
	{
		UpdateRecenter(DeltaSeconds);
	}
	if (URecipeViewWidget* Widget = GetViewWidget(); Widget && Widget->TickView(DeltaSeconds))
	{
		Panel->RequestRedraw();
	}
}

void ARestaurantRecipeViewActor::HandleClose(APawn* Viewer)
{
	if (!bOpen)
	{
		return;
	}
	UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: Close button"));
	if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
	{
		GameMode->SetRecipeVisible(false); // → OnRecipeVisibilityChanged(false) → CloseView
	}
	CloseView();
}

void ARestaurantRecipeViewActor::ApplyDebugActions()
{
	const bool bToggle = bDebugToggle;
	const bool bPressClose = bDebugPressClose;
	bDebugToggle = false;
	bDebugPressClose = false;

#if !UE_BUILD_SHIPPING
	if (bToggle)
	{
		if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
		{
			GameMode->ToggleRecipe(); // 走正式的路徑：GameMode → OnRecipeVisibilityChanged → OpenView／CloseView
		}
	}
	if (bPressClose && bOpen)
	{
		IRestaurantGazeTarget::Execute_OnGazeTriggered(CloseButton, UGameplayStatics::GetPlayerPawn(this, 0));
	}
#endif
}

#undef LOCTEXT_NAMESPACE
