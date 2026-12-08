#include "Interaction/ItemFlyout.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/NeilItemVisuals.h"

namespace
{
	// 0 → 1，最後超過一點再回來（彈性）
	float EaseOutBack(float T)
	{
		constexpr float C1 = 1.70158f;
		constexpr float C3 = C1 + 1.f;
		const float U = T - 1.f;
		return 1.f + C3 * U * U * U + C1 * U * U;
	}
}

AItemFlyout::AItemFlyout()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetCanEverAffectNavigation(false);
}

AItemFlyout* AItemFlyout::Spawn(UObject* WorldContext, ERestaurantItem Item, const FVector& From, APawn* Pawn, float Size)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UStaticMesh* ItemMesh = UNeilItemVisuals::GetItemMesh(Item);
	if (!World || !ItemMesh)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AItemFlyout* Flyout = World->SpawnActor<AItemFlyout>(From, FRotator::ZeroRotator, Params);
	if (!Flyout)
	{
		return nullptr;
	}

	// 模型置中在 Actor 原點，旋轉時才會繞著自己轉
	const float Scale = UNeilItemVisuals::GetFitScale(ItemMesh, Size);
	Flyout->Mesh->SetStaticMesh(ItemMesh);
	Flyout->Mesh->SetRelativeScale3D(FVector(Scale));
	Flyout->Mesh->SetRelativeLocation(-ItemMesh->GetBoundingBox().GetCenter() * Scale);

	Flyout->TargetPawn = Pawn;
	Flyout->StartLocation = From;
	Flyout->SetActorScale3D(FVector(0.01f));
	return Flyout;
}

FVector AItemFlyout::GetTarget() const
{
	// 飛到玩家視線正前方偏下（物品欄的方向）
	const APawn* Pawn = TargetPawn.Get();
	if (Pawn)
	{
		if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
		{
			if (PC->PlayerCameraManager)
			{
				const FRotator Rot = PC->PlayerCameraManager->GetCameraRotation();
				return PC->PlayerCameraManager->GetCameraLocation()
					+ Rot.Vector() * 35.f
					- FRotationMatrix(Rot).GetUnitAxis(EAxis::Z) * 28.f;
			}
		}
		FVector EyeLoc;
		FRotator EyeRot;
		Pawn->GetActorEyesViewPoint(EyeLoc, EyeRot);
		return EyeLoc + EyeRot.Vector() * 35.f - FVector(0, 0, 28.f);
	}
	// 沒有玩家（測試）：往上飛
	return StartLocation + FVector(0, 0, 120.f);
}

void AItemFlyout::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	const FVector PopLocation = StartLocation + FVector(0, 0, 18.f);

	if (Age < PopDuration)
	{
		// 彈出：放大到 1（略超過），往上跳，轉半圈
		const float T = Age / PopDuration;
		SetActorScale3D(FVector(FMath::Max(EaseOutBack(T), 0.01f)));
		SetActorLocation(FMath::Lerp(StartLocation, PopLocation, FMath::Sin(T * HALF_PI)));
		SetActorRotation(FRotator(0.f, 180.f * T, 0.f));
		return;
	}

	if (Age < PopDuration + HoldDuration)
	{
		// 停一下：上下輕晃，讓玩家看清楚拿到什麼
		const float T = (Age - PopDuration) / HoldDuration;
		SetActorScale3D(FVector(1.f));
		SetActorLocation(PopLocation + FVector(0, 0, 2.f * FMath::Sin(T * PI)));
		SetActorRotation(FRotator(0.f, 180.f + 90.f * T, 0.f));
		FlyStart = GetActorLocation();
		return;
	}

	const float T = (Age - PopDuration - HoldDuration) / FlyDuration;
	if (T >= 1.f)
	{
		Destroy();
		return;
	}

	// 飛向玩家：加速、往上拱一點。前段保持原大小（看得出來是朝自己飛過來），
	// 最後一段才快速縮小，像被吸進口袋
	const float Ease = T * T;
	const FVector Target = GetTarget();
	FVector Loc = FMath::Lerp(FlyStart, Target, Ease);
	Loc.Z += 25.f * FMath::Sin(T * PI);
	SetActorLocation(Loc);
	const float Shrink = FMath::Clamp((T - ShrinkStart) / (1.f - ShrinkStart), 0.f, 1.f);
	SetActorScale3D(FVector(FMath::Lerp(1.f, 0.1f, Shrink * Shrink)));
	SetActorRotation(FRotator(0.f, 270.f + 360.f * T, 0.f));
}
