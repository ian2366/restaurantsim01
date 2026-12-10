#include "Interaction/BloodStain.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

#define LOCTEXT_NAMESPACE "BloodStain"

namespace
{
	const FName StainFXSpawn(TEXT("FX_Spawn"));
	const FName StainFXPoof(TEXT("FX_Poof"));
	const FName StainFXClean(TEXT("FX_Clean"));
}

ABloodStain::ABloodStain()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 只有等煙、清的時候才 Tick

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void ABloodStain::BeginPlay()
{
	Super::BeginPlay();

	if (bSnapToFloor)
	{
		SnapToFloor();
	}
	SetupCollision();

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

	// 特效不跟著血漬的隨機大小、清的時候的縮小一起變
	bool bHasPoof = false;
	for (UActorComponent* Comp : GetComponents())
	{
		const bool bFX = Comp->ComponentHasTag(StainFXSpawn) || Comp->ComponentHasTag(StainFXPoof) || Comp->ComponentHasTag(StainFXClean);
		if (USceneComponent* Scene = Cast<USceneComponent>(Comp); Scene && bFX)
		{
			// 只改旗標不會重算世界變換，要自己更新
			Scene->SetUsingAbsoluteScale(true);
			Scene->SetRelativeScale3D(FVector::OneVector);
			Scene->UpdateComponentToWorld();
		}
		bHasPoof |= Comp->ComponentHasTag(StainFXPoof);
	}
	ActivateTagged(StainFXSpawn);
	if (bHasPoof)
	{
		PoofTimeLeft = PoofDelay;
		SetActorTickEnabled(true);
	}

	OnStainSpawned();
}

void ABloodStain::SnapToFloor()
{
	// ian 的客人倒地時把血漬生在「膠囊底部」；客人坐在凳子上時那裡是半空。
	// 往下打一條只找靜態物件（WorldStatic）的線：這種查詢會回傳沿途所有表面，取最低、朝上的那個就是地板，凳子和桌面會被跳過。
	const FVector Location = GetActorLocation();
	const FVector Start = Location + FVector(0.f, 0.f, 5.f); // 生成點剛好在地板裡一點點也找得到
	const FVector End = Location - FVector(0.f, 0.f, FloorSearchDistance);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BloodStainFloor), /*bTraceComplex*/ false, this);
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params);

	const FHitResult* Floor = nullptr;
	for (const FHitResult& Hit : Hits)
	{
		if (Hit.ImpactNormal.Z > 0.7f && (!Floor || Hit.ImpactPoint.Z < Floor->ImpactPoint.Z))
		{
			Floor = &Hit;
		}
	}
	if (Floor)
	{
		SetActorLocation(FVector(Location.X, Location.Y, Floor->ImpactPoint.Z));
	}
	UE_LOG(LogTemp, Log, TEXT("[Neil] %s: spawned at Z %.0f, floor %s"), *GetActorNameOrLabel(), Location.Z,
		Floor ? *FString::Printf(TEXT("Z %.0f"), Floor->ImpactPoint.Z) : TEXT("not found"));
}

void ABloodStain::SetupCollision()
{
	TArray<UPrimitiveComponent*> Prims;
	GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* Prim : Prims)
	{
		if (Prim->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			continue; // 特效等本來就沒碰撞的不動
		}
		Prim->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Prim->SetCollisionResponseToAllChannels(ECR_Ignore);
		Prim->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block); // alex 的手把射線用 Visibility
	}
}

void ABloodStain::ActivateTagged(FName Tag)
{
	int32 Count = 0;
	for (UActorComponent* Comp : GetComponents())
	{
		if (Comp->ComponentHasTag(Tag))
		{
			Comp->Activate(/*bReset*/ true);
			UE_LOG(LogTemp, Log, TEXT("[Neil] %s: %s -> %s active=%d"), *GetActorNameOrLabel(), *Tag.ToString(), *Comp->GetName(), Comp->IsActive());
			++Count;
		}
	}
	if (Count == 0)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[Neil] %s: no component tagged %s"), *GetActorNameOrLabel(), *Tag.ToString());
	}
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
	ActivateTagged(StainFXClean);
	OnCleaningStarted();
	return HeldItem; // 打掃用具留在手上
}

void ABloodStain::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (PoofTimeLeft >= 0.f)
	{
		PoofTimeLeft -= DeltaSeconds;
		if (PoofTimeLeft < 0.f)
		{
			ActivateTagged(StainFXPoof);
		}
	}
	if (!bCleaning)
	{
		if (PoofTimeLeft < 0.f)
		{
			SetActorTickEnabled(false);
		}
		return;
	}

	if (CleanTimeLeft <= 0.f)
	{
		// 血漬已經清完，等特效播完
		TailLeft -= DeltaSeconds;
		if (TailLeft <= 0.f)
		{
			Destroy();
		}
		return;
	}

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
	if (bShrinkWhileCleaning)
	{
		SetActorScale3D(BaseScale * FMath::Lerp(0.05f, 1.f, Cleanliness));
	}

	if (CleanTimeLeft <= 0.f)
	{
		// 血漬本身消失；有清潔特效的話等它播完再 Destroy
		TArray<UStaticMeshComponent*> Meshes;
		GetComponents<UStaticMeshComponent>(Meshes);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			Mesh->SetVisibility(false);
		}
		bool bHasCleanFX = false;
		for (UActorComponent* Comp : GetComponents())
		{
			bHasCleanFX |= Comp->ComponentHasTag(StainFXClean);
		}
		TailLeft = bHasCleanFX ? FXTailTime : 0.f;
		if (TailLeft <= 0.f)
		{
			Destroy();
		}
	}
}

#undef LOCTEXT_NAMESPACE
