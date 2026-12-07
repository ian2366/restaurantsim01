#include "UI/RestaurantHUDActor.h"

#include "UI/RatingBarWidget.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"

#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

namespace RestaurantHUD
{
	void SetupWorldWidget(UWidgetComponent* Widget)
	{
		Widget->SetWidgetSpace(EWidgetSpace::World); // VR 一定要 World，Screen 在頭盔裡看不到
		Widget->SetBlendMode(EWidgetBlendMode::Transparent);
		Widget->SetTwoSided(false);
		Widget->SetDrawAtDesiredSize(false);
		Widget->SetPivot(FVector2D(0.5f, 0.5f));
		Widget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Widget->SetCollisionResponseToAllChannels(ECR_Ignore);
		Widget->SetGenerateOverlapEvents(false);
		Widget->SetCastShadow(false);
		Widget->SetReceivesDecals(false);
		Widget->CanCharacterStepUpOn = ECB_No;
		Widget->SetTickWhenOffscreen(true);
	}
}

ARestaurantHUDActor::ARestaurantHUDActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	RatingPanel = CreateDefaultSubobject<UWidgetComponent>(TEXT("RatingPanel"));
	RatingPanel->SetupAttachment(Root);
	RestaurantHUD::SetupWorldWidget(RatingPanel);
	RatingPanel->SetWidgetClass(URatingBarWidget::StaticClass());
	RatingPanel->SetDrawSize(URatingBarWidget::DesignSize);
}

void ARestaurantHUDActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyPanelTransform(RatingPanel, RatingPanelOffset, RatingPanelWorldWidth, URatingBarWidget::DesignSize);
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

	ApplyDebugRatingDelta();
}

void ARestaurantHUDActor::ApplyDebugRatingDelta()
{
	if (DebugRatingDelta == 0)
	{
		return;
	}

	const int32 Delta = DebugRatingDelta;
	DebugRatingDelta = 0;

#if !UE_BUILD_SHIPPING
	if (ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this))
	{
		const int32 Before = GameMode->GetRating();
		GameMode->AddRating(Delta); // 走正式的路徑：GameMode -> OnRatingChanged -> 評分條
		UE_LOG(LogRestaurantUI, Log, TEXT("HUD debug: AddRating(%+d), rating %d -> %d"), Delta, Before, GameMode->GetRating());
	}
	else
	{
		UE_LOG(LogRestaurantUI, Warning, TEXT("HUD debug: no ARestaurantGameMode, AddRating(%+d) ignored"), Delta);
	}
#endif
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

	UE_LOG(LogRestaurantUI, Log, TEXT("HUD: attached to %s.%s (rating panel offset %s)"),
		*Pawn->GetName(), *Camera->GetName(), *RatingPanelOffset.ToCompactString());
}

void ARestaurantHUDActor::ApplyPanelTransform(UWidgetComponent* Panel, const FVector& Offset, float WorldWidth, const FVector2D& DrawSize)
{
	if (!Panel)
	{
		return;
	}

	// 面板放在 Offset，正面朝向相機（WidgetComponent 的正面是 +X，所以轉向「指回相機」的方向）
	const FRotator FaceCamera = (-Offset).GetSafeNormal().Rotation();
	const float Scale = DrawSize.X > 0.f ? WorldWidth / DrawSize.X : 0.05f;
	Panel->SetRelativeTransform(FTransform(FaceCamera, Offset, FVector(Scale)));
}
