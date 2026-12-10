#include "Interaction/BloodStain.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "BloodStain"

namespace
{
	const FName StainFXSpawn(TEXT("FX_Spawn"));
	const FName StainFXPoof(TEXT("FX_Poof"));
	const FName StainFXClean(TEXT("FX_Clean"));
	const FName SquirtColorParam(TEXT("Color"));
	const int32 MaxSquirtBlobs = 8;
	const float SquirtSquashTime = 0.08f; // 一坨落地壓扁再併進那一灘
}

ABloodStain::ABloodStain()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 只有等煙、清的時候才 Tick

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 凳面上那一小灘：跟 BP 的 Pool 一樣是平面，坐著被打倒才打開
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	SeatPool = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SeatPool"));
	SeatPool->SetupAttachment(Root);
	SeatPool->SetStaticMesh(Plane.Object);
	SeatPool->SetCollisionEnabled(ECollisionEnabled::QueryOnly); // SetupCollision 會改成只擋光線
	SeatPool->SetCanEverAffectNavigation(false);
	SeatPool->SetCastShadow(false);
	SeatPool->SetVisibility(false);

	// 噴出來的番茄醬：先建好 MaxSquirtBlobs 顆球，BeginPlay 用到幾顆就開幾顆
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	for (int32 i = 0; i < MaxSquirtBlobs; ++i)
	{
		UStaticMeshComponent* Blob = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("SquirtBlob%d"), i));
		Blob->SetupAttachment(Root);
		Blob->SetStaticMesh(Sphere.Object);
		Blob->SetCollisionEnabled(ECollisionEnabled::NoCollision); // 只有一灘本身讓光線點得到
		Blob->SetCanEverAffectNavigation(false);
		Blob->SetCastShadow(false);
		Blob->SetVisibility(false);
		SquirtBlobs.Add(Blob);
	}
}

bool ABloodStain::IsSplatting() const
{
	const float GrowStart = Squirts.Num() > 0 ? SquirtFlightTime : 0.f;
	const float SquirtEnd = Squirts.Num() > 0 ? Squirts.Last().Launch + SquirtFlightTime + SquirtSquashTime : 0.f;
	return SplatTime < FMath::Max(GrowStart + SplatGrowTime, SquirtEnd);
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

	// 凳面那灘：放在椅面高度、大小跟地板那灘（BP 的 Pool）一樣再乘 SeatFit。Root 有縮放，相對座標要除回去
	FVector FloorPoolScale(1.5f, 1.5f, 1.f);
	{
		TArray<UStaticMeshComponent*> All;
		GetComponents<UStaticMeshComponent>(All);
		for (UStaticMeshComponent* M : All)
		{
			if (M != SeatPool && !IsSquirtBlob(M))
			{
				FloorPoolScale = M->GetRelativeScale3D(); // BP 的 Pool
				break;
			}
		}
	}
	if (bOnSeat)
	{
		SeatPool->SetRelativeLocation(FVector(0.f, 0.f, (SeatWorldZ - GetActorLocation().Z + SurfaceLift) / BaseScale.Z));
		SeatPool->SetRelativeScale3D(FloorPoolScale * SeatFit);
		SeatPool->SetVisibility(true);
	}
	else
	{
		SeatPool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	const float Seed = FMath::FRandRange(0.f, 100.f); // 每一灘形狀不一樣
	TArray<UStaticMeshComponent*> Meshes;
	GetComponents<UStaticMeshComponent>(Meshes);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		if (IsSquirtBlob(Mesh) || (Mesh == SeatPool && !bOnSeat))
		{
			continue;
		}
		StainMeshes.Add(Mesh);
		StainMeshBaseScales.Add(Mesh->GetRelativeScale3D());
		for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
		{
			if (Chosen)
			{
				Mesh->SetMaterial(Index, Chosen);
			}
			if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(Index))
			{
				MID->SetScalarParameterValue(CleanlinessParameterName, 1.f);
				MID->SetScalarParameterValue(SeedParameterName, Mesh == SeatPool ? Seed + 37.f : Seed);
				MID->SetScalarParameterValue(SpatterParameterName, Mesh == SeatPool ? 0.f : 1.f); // 凳面那灘不噴周圍小醬滴（會浮在半空）
				StainMIDs.Add(MID);
			}
		}
	}

	// 噴出來的番茄醬：從身體高度噴出，陸續落在那一灘裡面
	Squirts.Reset();
	const int32 Count = FMath::Min(SquirtBlobCount, SquirtBlobs.Num());
	for (int32 i = 0; i < Count; ++i)
	{
		FSquirt Sq;
		Sq.Start = FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), SquirtHeight);
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = SquirtLandRadius * FMath::Sqrt(FMath::FRand());
		Sq.End = FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 1.f);
		if (bOnSeat && i % 2 == 0)
		{
			// 坐著被打倒：一半落在凳面上（落點縮到椅面範圍內），一半噴到地上
			Sq.End = FVector(Sq.End.X * SeatFit * 0.5f, Sq.End.Y * SeatFit * 0.5f, SeatPool->GetRelativeLocation().Z + 0.5f);
		}
		if (bOnSeat)
		{
			Sq.Start.Z = FMath::Max(Sq.Start.Z, SeatPool->GetRelativeLocation().Z + 40.f); // 從坐著的身體高度噴出來
		}
		Sq.Launch = Count > 1 ? SquirtSpread * i / (Count - 1) : 0.f;
		Sq.Size = FMath::FRandRange(SquirtBlobSize.X, FMath::Max(SquirtBlobSize.X, SquirtBlobSize.Y));
		Squirts.Add(Sq);
		if (SquirtMaterial)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(SquirtMaterial, this);
			MID->SetVectorParameterValue(SquirtColorParam, SquirtColor);
			SquirtBlobs[i]->SetMaterial(0, MID);
		}
	}

	// 噴出來、落地、一灘「啪」一下長出來
	SplatTime = 0.f;
	UpdateSplat();
	SetActorTickEnabled(true);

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

bool ABloodStain::IsSeatStained(const UObject* WorldContextObject, FVector SeatLocation, float Radius)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ABloodStain> It(World); It; ++It)
	{
		const ABloodStain* Stain = *It;
		if (IsValid(Stain) && Stain->IsOnSeat() && !Stain->IsCleaned() && Stain->SeatPool
			&& FVector::Dist2D(Stain->SeatPool->GetComponentLocation(), SeatLocation) <= Radius)
		{
			return true;
		}
	}
	return false;
}

void ABloodStain::UpdateSplat()
{
	// 一灘：第一坨落地才開始長；前 70% 的時間從 0 長到 1 + Overshoot（先快後慢），剩下 30% 彈回 1
	const float GrowStart = Squirts.Num() > 0 ? SquirtFlightTime : 0.f;
	const float G = FMath::Clamp((SplatTime - GrowStart) / SplatGrowTime, 0.f, 1.f);
	const float Peak = 1.f + SplatOvershoot;
	const float S = G < 0.7f
		? Peak * FMath::InterpEaseOut(0.f, 1.f, G / 0.7f, 2.5f)
		: FMath::Lerp(Peak, 1.f, FMath::SmoothStep(0.f, 1.f, (G - 0.7f) / 0.3f));
	for (int32 i = 0; i < StainMeshes.Num(); ++i)
	{
		if (StainMeshes[i])
		{
			StainMeshes[i]->SetRelativeScale3D(StainMeshBaseScales[i] * FMath::Max(S, 0.01f));
		}
	}

	// 每一坨：沒噴出前藏著 → 畫弧線飛（沿著飛的方向拉長）→ 落地壓扁 → 藏起來（已經併進那一灘）
	for (int32 i = 0; i < Squirts.Num(); ++i)
	{
		UStaticMeshComponent* Blob = SquirtBlobs[i];
		const FSquirt& Sq = Squirts[i];
		const float T = SplatTime - Sq.Launch;
		const float D = Sq.Size / 100.f; // 引擎的球直徑 100 cm
		if (T < 0.f || T >= SquirtFlightTime + SquirtSquashTime)
		{
			Blob->SetVisibility(false);
			continue;
		}
		Blob->SetVisibility(true);
		if (T < SquirtFlightTime)
		{
			const float U = T / SquirtFlightTime;
			const FVector Pos = FMath::Lerp(Sq.Start, Sq.End, U) + FVector(0.f, 0.f, SquirtArc * 4.f * U * (1.f - U));
			const FVector Vel = (Sq.End - Sq.Start) + FVector(0.f, 0.f, SquirtArc * 4.f * (1.f - 2.f * U));
			Blob->SetRelativeLocationAndRotation(Pos, FRotationMatrix::MakeFromZ(Vel.GetSafeNormal()).Rotator());
			Blob->SetRelativeScale3D(FVector(D, D, D * 1.8f));
		}
		else
		{
			const float K = (T - SquirtFlightTime) / SquirtSquashTime;
			Blob->SetRelativeLocationAndRotation(Sq.End - FVector(0.f, 0.f, 0.5f), FRotator::ZeroRotator);
			Blob->SetRelativeScale3D(FMath::Lerp(FVector(D, D, D * 1.8f), FVector(D * 1.6f, D * 1.6f, D * 0.2f), K));
		}
	}
}

void ABloodStain::SnapToFloor()
{
	// ian 的客人倒地時把血漬生在「膠囊底部」：站著是地板；坐著被打倒時實際上也在地板附近（2026-12-10 log：Z 2），
	// 但 XY 在凳子正上方。所以從生成點上方 SeatSearchHeight 往下找，起點就在物體裡面的命中不算（不然會放進實心凳子裡，看不到）。
	// 往下打一條只找靜態物件（WorldStatic）的線：這種查詢會回傳沿途所有表面。
	//   最低、朝上的 = 地板；最高、朝上的 = 正下方第一個表面（坐著時就是凳面）。
	// 坐著（最高的比地板高 SeatMinHeight 以上）→ 地板一大灘＋凳面一小灘（縮到椅面放得下）；站著 → 只有地板。
	const FVector Location = GetActorLocation();
	const FVector Start = Location + FVector(0.f, 0.f, SeatSearchHeight);
	const FVector End = Location - FVector(0.f, 0.f, FloorSearchDistance);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BloodStainFloor), /*bTraceComplex*/ false, this);
	TArray<FHitResult> Hits;
	GetWorld()->LineTraceMultiByObjectType(Hits, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params);

	const FHitResult* Floor = nullptr;
	const FHitResult* Top = nullptr;
	for (const FHitResult& Hit : Hits)
	{
		if (Hit.bStartPenetrating || Hit.ImpactNormal.Z <= 0.7f)
		{
			continue; // 起點在物體裡面、或不是朝上的表面
		}
		if (!Floor || Hit.ImpactPoint.Z < Floor->ImpactPoint.Z)
		{
			Floor = &Hit;
		}
		if (!Top || Hit.ImpactPoint.Z > Top->ImpactPoint.Z)
		{
			Top = &Hit;
		}
	}

	bOnSeat = bStainOnSeat && Floor && Top && Top->ImpactPoint.Z > Floor->ImpactPoint.Z + SeatMinHeight;
	const FHitResult* Surface = Floor; // 一律放地板（到處噴）；坐著的話凳面那灘另外放
	if (bOnSeat)
	{
		SeatWorldZ = Top->ImpactPoint.Z;
	}
	if (bOnSeat)
	{
		// 椅面大小：用那張椅子的邊界框（凳子的 XY 大約就是椅面）
		const FVector Extent = Top->GetComponent() ? Top->GetComponent()->Bounds.BoxExtent : FVector(20.f);
		SeatFit = FMath::Clamp(FMath::Min(Extent.X, Extent.Y) * 1.1f / StainRadius, 0.25f, 1.f);
	}
	if (Surface)
	{
		SetActorLocation(FVector(Location.X, Location.Y, Surface->ImpactPoint.Z + SurfaceLift)); // 微微浮起，縮小時不會和表面打架閃爍
	}
	UE_LOG(LogTemp, Log, TEXT("[Neil] %s: spawned at Z %.0f, floor %s, %s"), *GetActorNameOrLabel(), Location.Z,
		Floor ? *FString::Printf(TEXT("Z %.0f"), Floor->ImpactPoint.Z) : TEXT("not found"),
		bOnSeat ? *FString::Printf(TEXT("on seat %s Z %.0f (fit %.2f)"), *GetNameSafe(Top->GetActor()), Top->ImpactPoint.Z, SeatFit) : TEXT("on floor"));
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
		? LOCTEXT("Clean", "清理番茄醬")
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

	if (IsSplatting() && !IsCleaned())
	{
		SplatTime += DeltaSeconds;
		UpdateSplat();
	}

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
		if (PoofTimeLeft < 0.f && !IsSplatting())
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
		OnCleaned.Broadcast(this);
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
