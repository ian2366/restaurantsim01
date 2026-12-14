#include "UI/RecipeViewActor.h"

#include "UI/RecipeViewWidget.h"
#include "UI/RestaurantHUDActor.h"
#include "UI/RestaurantHUDSubsystem.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"
#include "Systems/RestaurantLevelSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

ARestaurantRecipeViewActor::ARestaurantRecipeViewActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	// 不用 Tick Even When Paused：暫停時 GameMode 會先把配方畫面關掉，暫停中也打不開
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Panel = CreateDefaultSubobject<UWidgetComponent>(TEXT("Panel"));
	Panel->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(Panel);
	Panel->SetWidgetClass(URecipeViewWidget::StaticClass());
	Panel->SetDrawSize(URecipeViewWidget::DesignSize);
	Panel->SetTranslucentSortPriority(105); // 在 HUD 上面、暫停選單（110）和結算畫面（112）下面
}

void ARestaurantRecipeViewActor::BeginPlay()
{
	Super::BeginPlay();

	if (UMaterialInterface* NoDepth = FRestaurantUIStyle::GetNoDepthWidgetMaterial())
	{
		Panel->SetMaterial(0, NoDepth); // 前面有櫃台、客人也看得到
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
	if (!UpdatePlacement())
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: no player camera, recipe not shown"));
		return;
	}

	bOpen = true;
	SetActorHiddenInGame(false);
	Panel->SetVisibility(true);
	if (URecipeViewWidget* Widget = GetViewWidget())
	{
		Widget->PlayOpen();
	}
	Panel->RequestRedraw();
	UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: opened (%s)"), bOnHand ? TEXT("left hand") : TEXT("desktop, lower left"));
}

void ARestaurantRecipeViewActor::CloseView()
{
	const bool bWasOpen = bOpen;
	bOpen = false;
	Panel->SetVisibility(false);
	SetActorHiddenInGame(true);
	if (bWasOpen)
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("RecipeView: closed"));
	}
}

bool ARestaurantRecipeViewActor::UpdatePlacement()
{
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		return false;
	}

	// 左手跟物品欄用同一個判斷（ARestaurantHUDActor），不會一個在手上、一個在畫面上
	const URestaurantHUDSubsystem* HUD = GetWorld()->GetSubsystem<URestaurantHUDSubsystem>();
	const ARestaurantHUDActor* HUDActor = HUD ? HUD->GetHUDActor() : nullptr;
	USceneComponent* Hand = HUDActor ? HUDActor->FindPanelHand() : nullptr;
	USceneComponent* WantedParent = Hand ? Hand : Camera;
	bOnHand = Hand != nullptr;

	// 掛在手（相機）底下，而不是只設世界座標：VR 的 Late Update 才會一起修正，卡片不會慢半拍
	if (CardParent.Get() != WantedParent)
	{
		Panel->AttachToComponent(WantedParent, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		CardParent = WantedParent;
	}

	const float PixelWidth = URecipeViewWidget::DesignSize.X;
	if (bOnHand)
	{
		const FTransform Placement = FRestaurantUIStyle::ComputeHandPanelTransform(Camera->GetComponentLocation(),
			Camera->GetRightVector(), Hand->GetComponentLocation(), CardHandRight, CardHandUp);
		Panel->SetWorldLocationAndRotation(Placement.GetLocation(), Placement.GetRotation());
		Panel->SetWorldScale3D(FVector(CardHandWorldWidth / PixelWidth));
	}
	else
	{
		// 跟畫面平行（不轉向相機），在畫面上才是正的長方形
		Panel->SetRelativeTransform(FTransform(FRotator(0.f, 180.f, 0.f), CardDesktopOffset, FVector(CardDesktopWorldWidth / PixelWidth)));
	}
	return true;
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

	UpdatePlacement(); // 跟著左手；頭盔晚一點才開、換 Pawn 時也會重新掛
	if (URecipeViewWidget* Widget = GetViewWidget(); Widget && Widget->TickView(DeltaSeconds))
	{
		Panel->RequestRedraw();
	}
}

void ARestaurantRecipeViewActor::ApplyDebugActions()
{
	const bool bToggle = bDebugToggle;
	bDebugToggle = false;

#if !UE_BUILD_SHIPPING
	if (bToggle)
	{
		if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
		{
			GameMode->ToggleRecipe(); // 走正式的路徑：GameMode → OnRecipeVisibilityChanged → OpenView／CloseView
		}
	}
#endif
}

