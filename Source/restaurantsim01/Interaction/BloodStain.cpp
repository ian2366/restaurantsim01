#include "Interaction/BloodStain.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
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

	// 拖地
	constexpr int32 MopRows = 5;          // 來回拖幾排（M_Neil_WetSwipe 也是 5 排）
	constexpr int32 SparklePoolSize = 24;
	constexpr int32 BubblePoolSize = 28;
	const FName WetProgressParam(TEXT("Progress"));
	const FName WetFadeParam(TEXT("Fade"));
	const FName FxGlowParam(TEXT("Glow"));
	float Smooth01(float X) { return FMath::SmoothStep(0.f, 1.f, X); }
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

	// 拖把和濕地板：清的時候才出現
	Mop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mop"));
	Mop->SetupAttachment(Root);
	Mop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mop->SetCanEverAffectNavigation(false);
	Mop->SetVisibility(false);

	WetSheen = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WetSheen"));
	WetSheen->SetupAttachment(Root);
	WetSheen->SetStaticMesh(Plane.Object);
	WetSheen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WetSheen->SetCanEverAffectNavigation(false);
	WetSheen->SetCastShadow(false);
	WetSheen->SetVisibility(false);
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
			if (M != SeatPool && !IsSquirtBlob(M) && !IsMopPart(M))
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
		if (IsSquirtBlob(Mesh) || IsMopPart(Mesh) || (Mesh == SeatPool && !bOnSeat))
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

	if (DemoCleanDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(DemoCleanTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			Interact_Implementation(nullptr, ERestaurantItem::CleaningTool);
		}), DemoCleanDelay, false);
	}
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
	bMopping = Mop && Mop->GetStaticMesh();
	CleanElapsed = 0.f;
	CleanTimeLeft = bMopping ? MopInTime + MopStrokeTime : CleanDuration;
	if (bMopping)
	{
		StartMopping(InteractingPawn);
	}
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

	CleanElapsed += DeltaSeconds;
	if (bMopping)
	{
		UpdateMopping(DeltaSeconds);
	}

	if (CleanTimeLeft <= 0.f)
	{
		// 血漬已經清完，等特效（拖把收起來、地板乾掉、星星）播完
		TailLeft -= DeltaSeconds;
		if (TailLeft <= 0.f && !HasLiveMopFx())
		{
			Destroy();
		}
		return;
	}

	CleanTimeLeft = FMath::Max(CleanTimeLeft - DeltaSeconds, 0.f);
	// 拖地：番茄醬被濕地板蓋住的同時慢慢淡掉（凳面那灘也一起）
	const float Cleanliness = bMopping
		? 1.f - FMath::SmoothStep(0.1f, 1.f, MopProgress)
		: CleanTimeLeft / CleanDuration; // 1 → 0
	for (UMaterialInstanceDynamic* MID : StainMIDs)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(CleanlinessParameterName, Cleanliness);
		}
	}
	// 材質沒有 Cleanliness 參數時也看得出在消失：一起縮小
	if (bShrinkWhileCleaning && !bMopping)
	{
		SetActorScale3D(BaseScale * FMath::Lerp(0.05f, 1.f, Cleanliness));
	}

	if (CleanTimeLeft <= 0.f)
	{
		OnCleaned.Broadcast(this);
		// 血漬本身消失；有清潔特效的話等它播完再 Destroy
		for (UStaticMeshComponent* Mesh : StainMeshes)
		{
			if (Mesh)
			{
				Mesh->SetVisibility(false);
			}
		}
		for (UStaticMeshComponent* Blob : SquirtBlobs)
		{
			Blob->SetVisibility(false);
		}
		bool bHasCleanFX = false;
		for (UActorComponent* Comp : GetComponents())
		{
			bHasCleanFX |= Comp->ComponentHasTag(StainFXClean);
		}
		TailLeft = bHasCleanFX ? FXTailTime : 0.f;
		if (bMopping)
		{
			TailLeft = FMath::Max(TailLeft, FMath::Max(MopOutTime, WetHoldTime + WetFadeTime));
		}
		if (TailLeft <= 0.f)
		{
			Destroy();
		}
	}
}

// ---- 拖地動畫 ----

void ABloodStain::StartMopping(const APawn* InteractingPawn)
{
	MopCenter = GetActorLocation();
	// 沒有玩家（測試、錄影）就當作玩家站在 -Y 那邊
	FVector ToPlayer = InteractingPawn ? InteractingPawn->GetActorLocation() - MopCenter : -FVector::YAxisVector;
	ToPlayer.Z = 0.f;
	MopF = ToPlayer.GetSafeNormal(UE_SMALL_NUMBER, FVector::XAxisVector);
	MopU = FVector::CrossProduct(FVector::UpVector, MopF).GetSafeNormal();

	// 拖的範圍：蓋住地上那一灘（不含凳面那灘）
	MopRadius = MopAreaRadius;
	if (MopRadius <= 0.f)
	{
		float R = 25.f;
		for (UStaticMeshComponent* Mesh : StainMeshes)
		{
			if (Mesh && Mesh != SeatPool)
			{
				const FBoxSphereBounds B = Mesh->Bounds;
				R = FMath::Max(R, FVector::Dist2D(B.Origin, MopCenter) + FMath::Max(B.BoxExtent.X, B.BoxExtent.Y) * 0.9f);
			}
		}
		MopRadius = FMath::Min(R, 85.f); // 蓋到周圍的小醬滴
	}

	MopBaseScale = Mop->GetRelativeScale3D(); // BP 設的拖把大小，不跟著番茄醬隨機大小變
	Mop->SetUsingAbsoluteScale(true);
	Mop->SetVisibility(true);
	LastMopHead = MopUVToWorld(MopHeadUV(0.f));

	if (WetMaterial)
	{
		WetMID = UMaterialInstanceDynamic::Create(WetMaterial, this);
		WetMID->SetScalarParameterValue(WetProgressParam, 0.f);
		WetMID->SetScalarParameterValue(WetFadeParam, 1.f);
		WetSheen->SetMaterial(0, WetMID);
		WetSheen->SetUsingAbsoluteScale(true);
		WetSheen->SetWorldLocationAndRotation(MopCenter + FVector(0.f, 0.f, 0.4f), FRotationMatrix::MakeFromXY(MopU, -MopF).Rotator()); // 法線朝上（U × -F = 上）
		WetSheen->SetWorldScale3D(FVector(MopRadius * 2.f / 100.f, MopRadius * 2.f / 100.f, 1.f)); // 引擎平面 100 cm
		WetSheen->SetVisibility(true);
	}

	// 星星、泡泡：第一次清才建
	if (SparkleMaterial && Sparkles.Num() == 0)
	{
		for (int32 i = 0; i < SparklePoolSize; ++i)
		{
			UMaterialBillboardComponent* Star = NewObject<UMaterialBillboardComponent>(this);
			Star->SetupAttachment(Root);
			Star->SetUsingAbsoluteScale(true);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(SparkleMaterial, this);
			Star->AddElement(MID, nullptr, false, 8.f, 8.f, nullptr);
			Star->SetVisibility(false);
			Star->RegisterComponent();
			Sparkles.Add(Star);
			SparkleMIDs.Add(MID);
		}
		SparkleState.SetNum(SparklePoolSize);
	}
	if (BubbleMaterial && Bubbles.Num() == 0)
	{
		UStaticMesh* Sphere = SquirtBlobs.Num() > 0 ? SquirtBlobs[0]->GetStaticMesh() : nullptr;
		for (int32 i = 0; i < BubblePoolSize; ++i)
		{
			UStaticMeshComponent* Bubble = NewObject<UStaticMeshComponent>(this);
			Bubble->SetupAttachment(Root);
			Bubble->SetStaticMesh(Sphere);
			Bubble->SetUsingAbsoluteScale(true);
			Bubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bubble->SetCanEverAffectNavigation(false);
			Bubble->SetCastShadow(false);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BubbleMaterial, this);
			Bubble->SetMaterial(0, MID);
			Bubble->SetVisibility(false);
			Bubble->RegisterComponent();
			Bubbles.Add(Bubble);
			BubbleMIDs.Add(MID);
		}
		BubbleState.SetNum(BubblePoolSize);
	}
}

FVector2D ABloodStain::MopHeadUV(float Progress) const
{
	// 5 排來回（第 0 排最遠、往玩家那邊拖過來），每排先慢後快再慢；排尾順勢移到下一排
	const float P = FMath::Clamp(Progress, 0.f, 1.f) * MopRows;
	const int32 Row = FMath::Min(FMath::FloorToInt(P), MopRows - 1);
	const float Frac = FMath::Clamp(P - Row, 0.f, 1.f);
	const float F = Smooth01(Frac);
	const float U = (Row % 2 == 0) ? F : 1.f - F;
	float V = (Row + 0.5f) / MopRows;
	if (Row < MopRows - 1)
	{
		V += FMath::SmoothStep(0.82f, 1.f, Frac) / MopRows;
	}
	return FVector2D(FMath::Lerp(0.1f, 0.9f, U), V);
}

FVector ABloodStain::MopUVToWorld(const FVector2D& UV) const
{
	// UV (0,0) = 左、最遠；(1,1) = 右、最靠近玩家
	return MopCenter + MopU * FMath::Lerp(-MopRadius, MopRadius, UV.X) + MopF * FMath::Lerp(-MopRadius, MopRadius, UV.Y);
}

void ABloodStain::UpdateMopping(float DeltaSeconds)
{
	const float T = CleanElapsed;
	const float StrokeEnd = MopInTime + MopStrokeTime;
	MopProgress = FMath::Clamp((T - MopInTime) / MopStrokeTime, 0.f, 1.f);
	// 濕地板露出到哪：跟拖把頭同一個緩動，邊緣剛好在拖把頭底下
	const float P = MopProgress * MopRows;
	const int32 Row = FMath::Min(FMath::FloorToInt(P), MopRows - 1);
	const float Reveal = (Row + Smooth01(FMath::Clamp(P - Row, 0.f, 1.f))) / MopRows;

	// ---- 拖把 ----
	const FVector2D HeadUV = MopHeadUV(MopProgress);
	FVector Head = MopUVToWorld(HeadUV);
	float Lift = 0.f;
	float Scale = 1.f;
	if (T < MopInTime)
	{
		const float A = T / MopInTime;
		Lift = 35.f * FMath::Square(1.f - A);     // 從上面落下來
		Scale = FMath::Lerp(0.6f, 1.f, Smooth01(A));
	}
	else if (T > StrokeEnd)
	{
		const float O = FMath::Clamp((T - StrokeEnd) / MopOutTime, 0.f, 1.f);
		Lift = 40.f * O * O;                        // 收起來
		Scale = 1.f - Smooth01(FMath::Max(O - 0.3f, 0.f) / 0.7f);
	}
	const bool bMopVisible = T <= StrokeEnd + MopOutTime;
	Mop->SetVisibility(bMopVisible);
	if (bMopVisible)
	{
		// 把手往玩家那邊斜；左右拖的時候手在前、拖把頭拖在後面，把手往移動方向倒
		const float RowFrac = FMath::Clamp(P - Row, 0.f, 1.f);
		const float Dir = (Row % 2 == 0) ? 1.f : -1.f;
		const float Speed = (T >= MopInTime && T <= StrokeEnd) ? FMath::Sin(RowFrac * PI) : 0.f;
		const float LeanRad = FMath::DegreesToRadians(MopLean);
		const FVector Handle = (MopF * FMath::Sin(LeanRad) + FVector::UpVector * FMath::Cos(LeanRad) + MopU * Dir * Speed * 0.35f).GetSafeNormal();
		Mop->SetWorldLocationAndRotation(Head + FVector(0.f, 0.f, Lift), FRotationMatrix::MakeFromZX(Handle, MopF).Rotator());
		Mop->SetWorldScale3D(MopBaseScale * FMath::Max(Scale, 0.01f));
	}

	// ---- 濕地板：跟著拖把露出來，拖完亮一下再乾掉 ----
	if (WetMID)
	{
		const float Fade = 1.f - Smooth01((T - StrokeEnd - WetHoldTime) / WetFadeTime);
		WetMID->SetScalarParameterValue(WetProgressParam, Reveal);
		WetMID->SetScalarParameterValue(WetFadeParam, Fade);
		WetSheen->SetVisibility(Fade > 0.001f);
	}

	// ---- 泡泡（拖把頭冒出來）、星星（乾淨的地方閃） ----
	const bool bStroking = T >= MopInTime && T <= StrokeEnd;
	if (bStroking && Bubbles.Num() > 0)
	{
		BubbleAccum += 22.f * DeltaSeconds;
		while (BubbleAccum >= 1.f)
		{
			BubbleAccum -= 1.f;
			const FVector Around = FMath::Lerp(LastMopHead, Head, FMath::FRand())
				+ (MopU * FMath::FRandRange(-1.f, 1.f) + MopF * FMath::FRandRange(-1.f, 1.f)) * 12.f;
			SpawnMopFx(BubbleState, Around + FVector(0.f, 0.f, FMath::FRandRange(1.f, 5.f)),
				FVector(FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(-6.f, 6.f), FMath::FRandRange(8.f, 20.f)),
				FMath::FRandRange(0.5f, 0.9f), FMath::FRandRange(1.5f, 4.5f));
		}
	}
	const bool bSparkling = T >= MopInTime + 0.3f && T <= StrokeEnd + WetHoldTime + WetFadeTime * 0.5f;
	if (bSparkling && Sparkles.Num() > 0)
	{
		SparkleAccum += (T > StrokeEnd ? 16.f : 9.f) * DeltaSeconds;
		while (SparkleAccum >= 1.f)
		{
			SparkleAccum -= 1.f;
			// 在已經拖乾淨的地方隨機挑一點
			const float Pick = FMath::FRand() * Reveal;
			const FVector2D UV(FMath::FRandRange(0.1f, 0.9f), FMath::Clamp(Pick + FMath::FRandRange(-0.05f, 0.05f), 0.05f, 0.95f));
			SpawnMopFx(SparkleState, MopUVToWorld(UV) + FVector(0.f, 0.f, FMath::FRandRange(2.f, 12.f)), FVector(0.f, 0.f, 4.f),
				FMath::FRandRange(0.45f, 0.7f), FMath::FRandRange(9.f, 16.f));
		}
	}
	LastMopHead = Head;
	UpdateMopFx(DeltaSeconds);
}

void ABloodStain::SpawnMopFx(TArray<FMopFx>& States, const FVector& Pos, const FVector& Vel, float Life, float Size)
{
	for (FMopFx& Fx : States)
	{
		if (Fx.Life > 0.f)
		{
			continue;
		}
		Fx.Pos = Pos;
		Fx.Vel = Vel;
		Fx.Age = 0.f;
		Fx.Life = Life;
		Fx.Size = Size;
		return;
	}
}

void ABloodStain::UpdateMopFx(float DeltaSeconds)
{
	for (int32 i = 0; i < SparkleState.Num() && i < Sparkles.Num(); ++i)
	{
		FMopFx& Fx = SparkleState[i];
		UMaterialBillboardComponent* Star = Sparkles[i];
		if (Fx.Life <= 0.f)
		{
			Star->SetVisibility(false);
			continue;
		}
		Fx.Age += DeltaSeconds;
		const float A = Fx.Age / Fx.Life;
		if (A >= 1.f)
		{
			Fx.Life = -1.f;
			Star->SetVisibility(false);
			continue;
		}
		Fx.Pos += Fx.Vel * DeltaSeconds;
		// 一閃：很快變大再縮回去
		const float Size = Fx.Size * FMath::Sin(A * PI) * (A < 0.3f ? 1.f + 0.4f * FMath::Sin(A / 0.3f * PI) : 1.f);
		Star->SetWorldLocation(Fx.Pos);
		if (Star->Elements.Num() > 0)
		{
			Star->Elements[0].BaseSizeX = Star->Elements[0].BaseSizeY = FMath::Max(Size, 0.1f);
			Star->MarkRenderStateDirty();
		}
		if (SparkleMIDs[i])
		{
			SparkleMIDs[i]->SetScalarParameterValue(FxGlowParam, 2.f * FMath::Sin(A * PI));
		}
		Star->SetVisibility(true);
	}

	const float Drag = FMath::Pow(0.3f, DeltaSeconds);
	for (int32 i = 0; i < BubbleState.Num() && i < Bubbles.Num(); ++i)
	{
		FMopFx& Fx = BubbleState[i];
		UStaticMeshComponent* Bubble = Bubbles[i];
		if (Fx.Life <= 0.f)
		{
			Bubble->SetVisibility(false);
			continue;
		}
		Fx.Age += DeltaSeconds;
		const float A = Fx.Age / Fx.Life;
		if (A >= 1.f)
		{
			Fx.Life = -1.f; // 「啵」破掉
			Bubble->SetVisibility(false);
			continue;
		}
		Fx.Pos += Fx.Vel * DeltaSeconds;
		Fx.Vel.X *= Drag;
		Fx.Vel.Y *= Drag;
		const float Size = Fx.Size * FMath::Min(A * 5.f, 1.f) * (A > 0.9f ? 1.f + (A - 0.9f) * 3.f : 1.f);
		Bubble->SetWorldLocation(Fx.Pos);
		Bubble->SetWorldScale3D(FVector(FMath::Max(Size, 0.05f) / 100.f));
		if (BubbleMIDs[i])
		{
			BubbleMIDs[i]->SetScalarParameterValue(FxGlowParam, 1.f);
		}
		Bubble->SetVisibility(true);
	}
}

bool ABloodStain::HasLiveMopFx() const
{
	for (const FMopFx& Fx : SparkleState)
	{
		if (Fx.Life > 0.f) return true;
	}
	for (const FMopFx& Fx : BubbleState)
	{
		if (Fx.Life > 0.f) return true;
	}
	return false;
}

int32 ABloodStain::GetVisibleSparkleCount() const
{
	int32 Count = 0;
	for (const UMaterialBillboardComponent* Star : Sparkles)
	{
		Count += (Star && Star->IsVisible()) ? 1 : 0;
	}
	return Count;
}

int32 ABloodStain::GetVisibleBubbleCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Bubble : Bubbles)
	{
		Count += (Bubble && Bubble->IsVisible()) ? 1 : 0;
	}
	return Count;
}

#undef LOCTEXT_NAMESPACE
