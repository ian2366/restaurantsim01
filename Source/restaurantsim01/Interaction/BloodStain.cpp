#include "Interaction/BloodStain.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "BloodStain"

ABloodStain::ABloodStain()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 只有清的那 0.5 秒才 Tick

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void ABloodStain::BeginPlay()
{
	Super::BeginPlay();

	if (bRandomYaw)
	{
		SetActorRotation(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f));
	}
	const float Scale = FMath::FRandRange(RandomScaleRange.X, FMath::Max(RandomScaleRange.X, RandomScaleRange.Y));
	BaseScale = GetActorScale3D() * Scale;
	SetActorScale3D(BaseScale);

	UMaterialInterface* Chosen = StainMaterials.Num() > 0 ? StainMaterials[FMath::RandRange(0, StainMaterials.Num() - 1)].Get() : nullptr;

	TArray<UStaticMeshComponent*> Meshes;
	GetComponents<UStaticMeshComponent>(Meshes);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
		{
			if (Chosen)
			{
				Mesh->SetMaterial(Index, Chosen);
			}
			if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(Index))
			{
				MID->SetScalarParameterValue(CleanlinessParameterName, 1.f);
				StainMIDs.Add(MID);
			}
		}
	}

	OnStainSpawned();
}

FText ABloodStain::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (bCleaning)
	{
		return FText::GetEmpty();
	}
	return HeldItem == ERestaurantItem::CleaningTool
		? LOCTEXT("Clean", "清理血漬")
		: LOCTEXT("NeedTool", "要拿打掃用具才能清");
}

bool ABloodStain::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	return !bCleaning && HeldItem == ERestaurantItem::CleaningTool;
}

ERestaurantItem ABloodStain::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	if (!CanInteract_Implementation(InteractingPawn, HeldItem))
	{
		return HeldItem;
	}

	bCleaning = true;
	CleanTimeLeft = CleanDuration;
	SetActorEnableCollision(false); // 清的過程中光線不再停在它身上
	SetActorTickEnabled(true);
	UE_LOG(LogTemp, Log, TEXT("[Neil] %s: cleaning"), *GetActorNameOrLabel());
	OnCleaningStarted();
	return HeldItem; // 打掃用具留在手上
}

void ABloodStain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	CleanTimeLeft = FMath::Max(CleanTimeLeft - DeltaSeconds, 0.f);
	const float Cleanliness = CleanTimeLeft / CleanDuration; // 1 → 0
	for (UMaterialInstanceDynamic* MID : StainMIDs)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(CleanlinessParameterName, Cleanliness);
		}
	}
	// 材質沒有 Cleanliness 參數時也看得出在消失：一起縮小
	SetActorScale3D(BaseScale * FMath::Lerp(0.05f, 1.f, Cleanliness));

	if (CleanTimeLeft <= 0.f)
	{
		Destroy();
	}
}

#undef LOCTEXT_NAMESPACE
