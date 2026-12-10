#include "Interaction/AssemblyStation.h"
#include "Interaction/NeilItemVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantRecipeLibrary.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "AssemblyStation"

namespace
{
	UStaticMeshComponent* MakeDisplay(AActor* Owner, USceneComponent* Parent, const TCHAR* Name, const FVector& Location)
	{
		UStaticMeshComponent* Display = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Display->SetupAttachment(Parent);
		Display->SetRelativeLocation(Location);
		Display->SetCollisionEnabled(ECollisionEnabled::NoCollision); // 光線打到檯面本身就好
		Display->SetCastShadow(true);
		return Display;
	}

	constexpr int32 SparkPoolSize = 160;
	constexpr int32 RayCount = 8;
	const FName GlowColorParam(TEXT("Color"));
	const FName GlowParam(TEXT("Glow"));

	// 時間軸（整段動畫 0～1）
	constexpr float LiftEnd = 0.15f;     // 飄起來、散開
	constexpr float OrbitEnd = 0.675f;   // 螺旋轉圈
	constexpr float MergeEnd = 0.775f;   // 縮進中間
	constexpr float FlashStart = 0.70f;  // 金光爆開
	constexpr float FlashEnd = 0.88f;
	constexpr float RevealAt = 0.78f;    // 菜彈出來

	float EaseOutCubic(float X) { X = FMath::Clamp(X, 0.f, 1.f); return 1.f - FMath::Pow(1.f - X, 3.f); }
	float EaseInQuad(float X) { X = FMath::Clamp(X, 0.f, 1.f); return X * X; }
	float Smooth(float X) { return FMath::SmoothStep(0.f, 1.f, X); }
}

AAssemblyStation::AAssemblyStation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 只有菜做好「彈一下」時才 Tick

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	IngredientDisplay0 = MakeDisplay(this, Root, TEXT("IngredientDisplay0"), FVector(0.f, 25.f, 5.f));
	IngredientDisplay1 = MakeDisplay(this, Root, TEXT("IngredientDisplay1"), FVector(0.f, 0.f, 5.f));
	IngredientDisplay2 = MakeDisplay(this, Root, TEXT("IngredientDisplay2"), FVector(0.f, -25.f, 5.f));
	DishDisplay = MakeDisplay(this, Root, TEXT("DishDisplay"), FVector(0.f, 0.f, 5.f));
	// 碗掛在菜底下：一起顯示、一起彈、一起放大
	DishBowl = MakeDisplay(this, DishDisplay, TEXT("DishBowl"), FVector::ZeroVector);
	DishBowl->SetVisibility(false);

	// 合成時中間爆開的金光（平常藏著）
	Flash = MakeDisplay(this, Root, TEXT("Flash"), FVector::ZeroVector);
	Flash->SetCastShadow(false);
	Flash->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	SparkMesh = Sphere.Object;
	RayMesh = Cylinder.Object;
	// GlowMaterial 在藍圖指定（M_Neil_GoldGlow）。不要在這裡用 FObjectFinder 載：會讓材質一直被引擎抓著，之後改材質會當機
	Flash->SetStaticMesh(SparkMesh);
}

void AAssemblyStation::BeginPlay()
{
	Super::BeginPlay();

	DisplayBaseLocations = {
		IngredientDisplay0->GetRelativeLocation(),
		IngredientDisplay1->GetRelativeLocation(),
		IngredientDisplay2->GetRelativeLocation(),
		DishDisplay->GetRelativeLocation(),
	};
	CreateEffectPool();
	RefreshDisplays();

	if (DemoIngredients.Num() > 0)
	{
		GetWorldTimerManager().SetTimer(DemoTimer, this, &AAssemblyStation::RunDemo, FMath::Max(DemoDelay, 0.01f), false);
	}
}

void AAssemblyStation::RunDemo()
{
	if (!IsCombining())
	{
		ReadyDish = ERestaurantItem::None; // 上一盤收掉
		Contents.Reset();
		RefreshDisplays();
		for (ERestaurantItem Item : DemoIngredients)
		{
			Interact_Implementation(nullptr, Item);
		}
	}
	if (DemoInterval > 0.f)
	{
		GetWorldTimerManager().SetTimer(DemoTimer, this, &AAssemblyStation::RunDemo, DemoInterval, false);
	}
}

void AAssemblyStation::CreateEffectPool()
{
	auto MakeEffect = [this](UStaticMesh* Mesh, TObjectPtr<UMaterialInstanceDynamic>& OutMID) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetupAttachment(Root);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->SetVisibility(false);
		Comp->RegisterComponent();
		OutMID = nullptr;
		if (GlowMaterial)
		{
			OutMID = Comp->CreateDynamicMaterialInstance(0, GlowMaterial);
			OutMID->SetVectorParameterValue(GlowColorParam, GlowColor);
		}
		return Comp;
	};

	Sparks.Reset();
	SparkMIDs.Reset();
	SparkState.SetNum(SparkPoolSize);
	for (int32 i = 0; i < SparkPoolSize; ++i)
	{
		TObjectPtr<UMaterialInstanceDynamic> MID;
		Sparks.Add(MakeEffect(SparkMesh, MID));
		SparkMIDs.Add(MID);
		SparkState[i] = FSpark();
	}

	Rays.Reset();
	RayMIDs.Reset();
	RayDirs.Reset();
	for (int32 i = 0; i < RayCount; ++i)
	{
		TObjectPtr<UMaterialInstanceDynamic> MID;
		Rays.Add(MakeEffect(RayMesh, MID));
		RayMIDs.Add(MID);
		// 往四周、偏上方放射（往下會插進檯面）
		const float Yaw = i * 360.f / RayCount + (i % 2 ? 12.f : -7.f);
		const float Pitch = (i % 2) ? 38.f : 8.f;
		RayDirs.Add(FRotator(Pitch, Yaw, 0.f).Vector());
	}

	FlashMID = nullptr;
	if (GlowMaterial)
	{
		FlashMID = Flash->CreateDynamicMaterialInstance(0, GlowMaterial);
		FlashMID->SetVectorParameterValue(GlowColorParam, GlowColor);
	}
}

bool AAssemblyStation::CanAccept(ERestaurantItem Item) const
{
	if (ReadyDish != ERestaurantItem::None || !URestaurantRecipeLibrary::CanPlaceInAssembly(Item))
	{
		return false;
	}

	// 放進去之後，現有食材 + Item 要還是某道菜配方的一部分
	TArray<ERestaurantItem> WouldHave = Contents;
	WouldHave.Add(Item);
	for (const FRestaurantRecipe& Recipe : URestaurantRecipeLibrary::GetAllRecipes())
	{
		TArray<ERestaurantItem> Remaining = Recipe.Ingredients;
		bool bFits = true;
		for (ERestaurantItem Have : WouldHave)
		{
			if (Remaining.RemoveSingle(Have) == 0)
			{
				bFits = false;
				break;
			}
		}
		if (bFits)
		{
			return true;
		}
	}
	return false;
}

FText AAssemblyStation::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (IsCombining())
	{
		return FText::GetEmpty(); // 動畫播完才能拿
	}
	if (HeldItem == ERestaurantItem::None)
	{
		if (ReadyDish != ERestaurantItem::None)
		{
			return FText::Format(LOCTEXT("TakeDish", "拿走{0}"), UEnum::GetDisplayValueAsText(ReadyDish));
		}
		if (Contents.Num() > 0)
		{
			return FText::Format(LOCTEXT("TakeBack", "拿回{0}"), UEnum::GetDisplayValueAsText(Contents.Last()));
		}
		return FText::GetEmpty();
	}
	return CanAccept(HeldItem)
		? FText::Format(LOCTEXT("Put", "放入{0}"), UEnum::GetDisplayValueAsText(HeldItem))
		: FText::GetEmpty();
}

bool AAssemblyStation::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	if (IsCombining())
	{
		return false;
	}
	if (HeldItem == ERestaurantItem::None)
	{
		return ReadyDish != ERestaurantItem::None || Contents.Num() > 0;
	}
	return CanAccept(HeldItem);
}

ERestaurantItem AAssemblyStation::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	if (IsCombining())
	{
		return HeldItem; // 播動畫中不收、不給
	}

	// 空手：先拿菜，沒有菜就拿回最後放的食材
	if (HeldItem == ERestaurantItem::None)
	{
		ERestaurantItem Taken = ERestaurantItem::None;
		if (ReadyDish != ERestaurantItem::None)
		{
			Taken = ReadyDish;
			ReadyDish = ERestaurantItem::None;
		}
		else if (Contents.Num() > 0)
		{
			Taken = Contents.Pop();
		}
		RefreshDisplays();
		OnContentsChanged();
		return Taken;
	}

	if (!CanAccept(HeldItem))
	{
		return HeldItem;
	}

	Contents.Add(HeldItem);
	const ERestaurantItem Dish = URestaurantRecipeLibrary::FindDish(Contents);
	if (Dish != ERestaurantItem::None)
	{
		const TArray<ERestaurantItem> Used = Contents;
		Contents.Reset();
		ReadyDish = Dish;
		if (CombineDuration > 0.f && DisplayBaseLocations.Num() >= 4)
		{
			StartCombine(Used); // 食材留在檯面上、菜先藏著，動畫裡才變出來
		}
		else
		{
			PopTimeLeft = DishPopDuration;
		}
		SetActorTickEnabled(true);
		UE_LOG(LogTemp, Log, TEXT("[Neil] %s: assembled %s"), *GetActorNameOrLabel(),
			*StaticEnum<ERestaurantItem>()->GetNameStringByValue(static_cast<int64>(Dish)));
	}
	RefreshDisplays();
	OnContentsChanged();
	if (Dish != ERestaurantItem::None)
	{
		OnDishAssembled(Dish);
	}
	return ERestaurantItem::None; // 放進去了，手上空了
}

void AAssemblyStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsCombining())
	{
		UpdateCombine(DeltaSeconds);
	}
	else if (PopTimeLeft > 0.f)
	{
		PopTimeLeft = FMath::Max(PopTimeLeft - DeltaSeconds, 0.f);
		const float T = 1.f - PopTimeLeft / DishPopDuration;      // 0 → 1
		const float Pop = 1.f + 0.35f * FMath::Sin(T * PI);        // 1 → 1.35 → 1
		DishDisplay->SetRelativeScale3D(DishBaseScale * (PopTimeLeft > 0.f ? Pop : 1.f));
	}
	if (RevealSparkleLeft > 0.f)
	{
		// 菜旁邊一圈繼續閃（參考影片最後盤子周圍的亮點）
		RevealSparkleLeft -= DeltaSeconds;
		AmbientAccum += 45.f * DeltaSeconds;
		const FTransform& ToWorld = GetActorTransform();
		while (AmbientAccum >= 1.f)
		{
			AmbientAccum -= 1.f;
			const float Angle = FMath::FRandRange(0.f, 2.f * PI);
			const float Radius = FMath::FRandRange(9.f, 17.f);
			const FVector Local = DisplayBaseLocations[3] + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, FMath::FRandRange(1.f, 9.f));
			SpawnSpark(ToWorld.TransformPosition(Local), FVector(0, 0, 6.f), 0.45f, SparkSize * FMath::FRandRange(0.6f, 1.1f), 3.f);
		}
	}
	UpdateSparks(DeltaSeconds);

	bool bSparksAlive = RevealSparkleLeft > 0.f;
	for (const FSpark& Spark : SparkState)
	{
		bSparksAlive |= Spark.Life > 0.f;
	}
	if (!IsCombining() && PopTimeLeft <= 0.f && !bSparksAlive)
	{
		SetActorTickEnabled(false);
	}
}

FVector AAssemblyStation::CombineCenter() const
{
	return DisplayBaseLocations[3] + FVector(0.f, 0.f, CombineOrbitHeight); // 組裝區本地座標
}

UStaticMeshComponent* AAssemblyStation::SlotDisplay(int32 Index) const
{
	switch (Index)
	{
	case 0: return IngredientDisplay0;
	case 1: return IngredientDisplay1;
	case 2: return IngredientDisplay2;
	default: return nullptr;
	}
}

void AAssemblyStation::StartCombine(const TArray<ERestaurantItem>& Items)
{
	CombineItems = Items;
	CombineItems.SetNum(FMath::Min(Items.Num(), 3));
	CombineTime = 0.f;
	PopTimeLeft = 0.f;
	SparkAccum = 0.f;
	AmbientAccum = 0.f;
	bDishRevealed = false;
	bRingBurst = false;

	RefreshDisplays(); // 食材先照原位顯示（菜藏著）

	const FVector Center = CombineCenter();
	const float BaseZ = DisplayBaseLocations[3].Z;
	CombineStart.Reset();
	CombineOrbitStart.Reset();
	CombineBaseScale.Reset();
	CombineBaseRotation.Reset();
	CombineEndOfOrbit.Reset();
	CombinePrevPos.Reset();
	TrailLast.Reset();
	TrailAccum = 0.f;
	RevealSparkleLeft = 0.f;
	for (int32 i = 0; i < CombineItems.Num(); ++i)
	{
		UStaticMeshComponent* Slot = SlotDisplay(i);
		CombineStart.Add(Slot->GetRelativeLocation());
		CombineBaseScale.Add(Slot->GetRelativeScale3D());
		CombineBaseRotation.Add(Slot->GetRelativeRotation());
		const float Angle = FMath::DegreesToRadians(90.f + i * 120.f);
		CombineOrbitStart.Add(FVector(Center.X + FMath::Cos(Angle) * CombineOrbitRadius,
			Center.Y + FMath::Sin(Angle) * CombineOrbitRadius, BaseZ + CombineLiftHeight));
		CombineEndOfOrbit.Add(CombineOrbitStart.Last());
		CombinePrevPos.Add(CombineStart.Last());
		TrailLast.Add(CombineStart.Last());
	}
}

void AAssemblyStation::UpdateCombine(float DeltaSeconds)
{
	CombineTime += DeltaSeconds;
	const float U = CombineTime / CombineDuration;
	const FVector Center = CombineCenter();
	const FTransform& ToWorld = GetActorTransform();
	const float BaseZ = DisplayBaseLocations[3].Z;
	constexpr float EndRadius = 3.f;

	// 光帶一秒切 40 段（跟幀率無關）
	TrailAccum += DeltaSeconds;
	constexpr float TrailStep = 1.f / 40.f;
	const bool bTrailSegment = TrailAccum >= TrailStep;
	if (bTrailSegment)
	{
		TrailAccum = FMath::Fmod(TrailAccum, TrailStep);
	}

	// ---- 食材：飄起來 → 螺旋轉 → 縮進中間 ----
	if (!bDishRevealed)
	{
		for (int32 i = 0; i < CombineItems.Num(); ++i)
		{
			UStaticMeshComponent* Slot = SlotDisplay(i);
			if (!Slot->IsVisible())
			{
				continue; // 這樣東西沒有模型
			}
			const float BaseAngle = FMath::DegreesToRadians(90.f + i * 120.f);
			FVector Pos;
			float Scale = 1.f;
			float Spin = 0.f;
			if (U < LiftEnd)
			{
				const float A = EaseOutCubic(U / LiftEnd);
				Pos = FMath::Lerp(CombineStart[i], CombineOrbitStart[i], A);
				Spin = A * 0.15f;
			}
			else if (U < OrbitEnd)
			{
				const float V = (U - LiftEnd) / (OrbitEnd - LiftEnd);
				const float Angle = BaseAngle + CombineTurns * 2.f * PI * FMath::Pow(V, 1.6f); // 越轉越快
				const float Radius = FMath::Lerp(CombineOrbitRadius, EndRadius, FMath::Pow(V, 1.3f));
				const float Z = FMath::Lerp(BaseZ + CombineLiftHeight, Center.Z, Smooth(V));
				Pos = FVector(Center.X + FMath::Cos(Angle) * Radius, Center.Y + FMath::Sin(Angle) * Radius, Z);
				CombineEndOfOrbit[i] = Pos;
				Scale = FMath::Lerp(1.f, 0.85f, V);
				Spin = 0.15f + V;
			}
			else
			{
				const float W = FMath::Clamp((U - OrbitEnd) / (MergeEnd - OrbitEnd), 0.f, 1.f);
				Pos = FMath::Lerp(CombineEndOfOrbit[i], Center, EaseInQuad(W));
				Scale = 0.85f * (1.f - EaseInQuad(W));
				Spin = 1.15f + W * 0.5f;
			}
			Slot->SetRelativeLocation(Pos);
			CombinePrevPos[i] = Pos;
			Slot->SetRelativeScale3D(CombineBaseScale[i] * FMath::Max(Scale, 0.001f));
			Slot->SetRelativeRotation(CombineBaseRotation[i] + FRotator(Spin * 360.f, Spin * 540.f, Spin * 200.f));

			// 後面拖一條金色光帶：一段段拉長的光接起來
			if (bTrailSegment)
			{
				if (U > LiftEnd * 0.5f && U < MergeEnd)
				{
					const FVector A = ToWorld.TransformPosition(TrailLast[i]);
					const FVector B = ToWorld.TransformPosition(Pos);
					const FVector Seg = B - A;
					if (Seg.Size() > 0.2f)
					{
						SpawnSpark((A + B) * 0.5f, FVector::ZeroVector, TrailLife, TrailWidth, 3.f,
							Seg + Seg.GetSafeNormal() * TrailWidth);
					}
				}
				TrailLast[i] = Pos;
			}

			// 旁邊撒亮點
			if (U > LiftEnd * 0.5f && U < MergeEnd)
			{
				const float Rate = SparkRate * DeltaSeconds;
				int32 Count = FMath::FloorToInt(Rate);
				Count += FMath::FRand() < (Rate - Count) ? 1 : 0;
				for (int32 k = 0; k < Count; ++k)
				{
					// 沿著這一格走過的路平均撒，轉很快時也連成一條光帶
					const FVector Along = FMath::Lerp(CombinePrevPos[i], Pos, (k + FMath::FRand()) / Count);
					const FVector Jitter = FMath::VRand() * FMath::FRandRange(0.f, 1.2f);
					SpawnSpark(ToWorld.TransformPosition(Along + Jitter), FMath::VRand() * 6.f + FVector(0, 0, 4.f),
						SparkLife * FMath::FRandRange(0.7f, 1.2f), SparkSize * FMath::FRandRange(0.6f, 1.2f), 3.f);
				}
			}
		}
	}

	// ---- 周圍零星閃光 ----
	if (U > LiftEnd && U < FlashEnd)
	{
		AmbientAccum += 14.f * DeltaSeconds;
		while (AmbientAccum >= 1.f)
		{
			AmbientAccum -= 1.f;
			const FVector Offset = FMath::VRand() * FMath::FRandRange(6.f, CombineOrbitRadius * 1.4f);
			SpawnSpark(ToWorld.TransformPosition(Center + Offset * FVector(1.f, 1.f, 0.6f)), FVector(0, 0, 5.f),
				0.45f, SparkSize * FMath::FRandRange(0.8f, 1.4f), 2.5f);
		}
	}

	// ---- 縮進中間後藏起食材 ----
	if (U >= MergeEnd || bDishRevealed)
	{
		for (int32 i = 0; i < CombineItems.Num(); ++i)
		{
			SlotDisplay(i)->SetVisibility(false, true);
		}
	}

	// ---- 金光爆開＋放射光芒 ----
	const FVector CenterWorld = ToWorld.TransformPosition(Center);
	const float F = (U - FlashStart) / (FlashEnd - FlashStart);
	const bool bFlash = F > 0.f && F < 1.f;
	Flash->SetVisibility(bFlash);
	if (bFlash)
	{
		const float Grow = F < 0.35f ? EaseOutCubic(F / 0.35f) : 1.f - 0.3f * (F - 0.35f) / 0.65f;
		Flash->SetWorldLocation(CenterWorld);
		Flash->SetWorldScale3D(FVector(FMath::Max(FlashSize * Grow, 0.1f) / 100.f));
		if (FlashMID)
		{
			FlashMID->SetScalarParameterValue(GlowParam, 4.f * FMath::Pow(1.f - F, 1.5f));
		}
	}
	for (int32 i = 0; i < Rays.Num(); ++i)
	{
		Rays[i]->SetVisibility(bFlash);
		if (!bFlash)
		{
			continue;
		}
		const float Length = RayLength * EaseOutCubic(F * 1.4f) * (i % 2 ? 0.75f : 1.f);
		const float Width = 1.8f * (1.f - F) + 0.2f;
		const FVector Dir = ToWorld.TransformVectorNoScale(RayDirs[i]);
		Rays[i]->SetWorldLocationAndRotation(CenterWorld + Dir * (Length * 0.5f + FlashSize * 0.15f),
			FRotationMatrix::MakeFromZ(Dir).Rotator());
		Rays[i]->SetWorldScale3D(FVector(Width / 100.f, Width / 100.f, FMath::Max(Length, 0.1f) / 100.f));
		if (RayMIDs[i])
		{
			RayMIDs[i]->SetScalarParameterValue(GlowParam, 3.f * (1.f - F));
		}
	}

	// ---- 菜從光裡彈出來 ----
	if (U >= RevealAt && !bDishRevealed)
	{
		bDishRevealed = true;
		for (int32 i = 0; i < CombineItems.Num(); ++i)
		{
			SlotDisplay(i)->SetRelativeRotation(CombineBaseRotation[i]);
		}
		RefreshDisplays(); // 現在顯示菜和碗、食材藏起來
	}
	if (bDishRevealed)
	{
		const float P = FMath::Clamp((U - RevealAt) / (1.f - RevealAt), 0.f, 1.f);
		const float Pop = P < 0.5f ? 1.3f * EaseOutCubic(P / 0.5f) : 1.3f - 0.3f * Smooth((P - 0.5f) / 0.5f);
		DishDisplay->SetRelativeScale3D(DishBaseScale * FMath::Max(Pop, 0.001f));

		if (!bRingBurst)
		{
			bRingBurst = true; // 一圈亮點往外散
			RevealSparkleLeft = RevealSparkleTime;
			const FVector DishWorld = ToWorld.TransformPosition(DisplayBaseLocations[3] + FVector(0, 0, 8.f));
			for (int32 k = 0; k < 16; ++k)
			{
				const FVector Dir = ToWorld.TransformVectorNoScale(FRotator(FMath::FRandRange(5.f, 30.f), k * 22.5f, 0.f).Vector());
				SpawnSpark(DishWorld + Dir * 6.f, Dir * FMath::FRandRange(45.f, 70.f), 0.5f, SparkSize * 1.2f, 3.5f);
			}
		}
	}

	if (U >= 1.f)
	{
		CombineTime = -1.f;
		DishDisplay->SetRelativeScale3D(DishBaseScale);
		Flash->SetVisibility(false);
		for (UStaticMeshComponent* Ray : Rays)
		{
			Ray->SetVisibility(false);
		}
		CombineItems.Reset();
	}
}

void AAssemblyStation::SpawnSpark(const FVector& Pos, const FVector& Vel, float Life, float Size, float Glow, const FVector& Stretch)
{
	for (int32 i = 0; i < SparkState.Num(); ++i)
	{
		FSpark& Spark = SparkState[i];
		if (Spark.Life > 0.f)
		{
			continue;
		}
		Spark.Pos = Pos;
		Spark.Vel = Vel;
		Spark.Age = 0.f;
		Spark.Life = FMath::Max(Life, 0.05f);
		Spark.Size = Size;
		Spark.Glow = Glow;
		Spark.Stretch = Stretch;
		if (!Stretch.IsNearlyZero())
		{
			Sparks[i]->SetWorldRotation(FRotationMatrix::MakeFromZ(Stretch).Rotator());
		}
		Sparks[i]->SetVisibility(true);
		return;
	}
	// 池子滿了就不噴這顆
}

void AAssemblyStation::UpdateSparks(float DeltaSeconds)
{
	const float Drag = FMath::Pow(0.08f, DeltaSeconds); // 很快慢下來，像飄散的光
	for (int32 i = 0; i < SparkState.Num(); ++i)
	{
		FSpark& Spark = SparkState[i];
		if (Spark.Life <= 0.f)
		{
			continue;
		}
		Spark.Age += DeltaSeconds;
		const float A = Spark.Age / Spark.Life;
		if (A >= 1.f)
		{
			Spark.Life = -1.f;
			Sparks[i]->SetVisibility(false);
			continue;
		}
		Spark.Pos += Spark.Vel * DeltaSeconds;
		Spark.Vel *= Drag;
		// 一出現就亮起來，然後越來越小、越來越暗
		Sparks[i]->SetWorldLocation(Spark.Pos);
		if (Spark.Stretch.IsNearlyZero())
		{
			const float Size = Spark.Size * FMath::Min(A * 6.f, 1.f) * (1.f - A * A);
			Sparks[i]->SetWorldScale3D(FVector(FMath::Max(Size, 0.01f) / 100.f));
		}
		else
		{
			// 光帶：越來越細，長度不變（前後段才接得起來）
			const float Width = Spark.Size * (1.f - A);
			Sparks[i]->SetWorldScale3D(FVector(FMath::Max(Width, 0.01f) / 100.f, FMath::Max(Width, 0.01f) / 100.f,
				Spark.Stretch.Size() / 100.f));
		}
		if (SparkMIDs[i])
		{
			SparkMIDs[i]->SetScalarParameterValue(GlowParam, Spark.Glow * (1.f - A));
		}
	}
}

int32 AAssemblyStation::GetVisibleSparkCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Spark : Sparks)
	{
		Count += (Spark && Spark->IsVisible()) ? 1 : 0;
	}
	return Count;
}

int32 AAssemblyStation::GetVisibleRayCount() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Ray : Rays)
	{
		Count += (Ray && Ray->IsVisible()) ? 1 : 0;
	}
	return Count;
}

void AAssemblyStation::RefreshDisplays()
{
	if (DisplayBaseLocations.Num() < 4)
	{
		return; // 還沒 BeginPlay
	}

	// 合成動畫前半段：檯面上還是那幾樣食材、菜先藏著
	const bool bShowCombineItems = IsCombining() && !bDishRevealed;
	const TArray<ERestaurantItem>& Shown = bShowCombineItems ? CombineItems : Contents;
	UStaticMeshComponent* Slots[] = { IngredientDisplay0, IngredientDisplay1, IngredientDisplay2 };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Slots); ++i)
	{
		ShowItem(Slots[i], Shown.IsValidIndex(i) ? Shown[i] : ERestaurantItem::None, DisplayBaseLocations[i]);
	}
	ShowItem(DishDisplay, bShowCombineItems ? ERestaurantItem::None : ReadyDish, DisplayBaseLocations[3]);
	DishBaseScale = DishDisplay->GetRelativeScale3D();
}

void AAssemblyStation::ShowItem(UStaticMeshComponent* Display, ERestaurantItem Item, const FVector& BaseLocation)
{
	const FRestaurantItemLook* Look = Item != ERestaurantItem::None ? ItemLooks.Find(Item) : nullptr;
	if (!Look || !Look->Mesh)
	{
		Display->SetVisibility(false, /*bPropagateToChildren*/ true);
		return;
	}
	// 洗過的菜不用 rayyo 帶水珠的模型（像蟲），改用菜的模型＋鮮豔光澤的 Overlay
	UMaterialInterface* Overlay = UNeilItemVisuals::CreateItemOverlay(Item, Display);
	Display->SetStaticMesh(Overlay ? UNeilItemVisuals::GetItemMesh(Item) : Look->Mesh.Get());
	Display->SetOverlayMaterial(Overlay);
	Display->SetRelativeLocation(BaseLocation + Look->Offset);
	Display->SetRelativeScale3D(Look->Scale);
	// 換模型時先清掉上一個物品的材質，再套這個物品的
	Display->EmptyOverrideMaterials();
	if (Look->Material)
	{
		for (int32 Index = 0; Index < Display->GetNumMaterials(); ++Index)
		{
			Display->SetMaterial(Index, Look->Material);
		}
	}
	Display->SetVisibility(true, /*bPropagateToChildren*/ true);
}

#undef LOCTEXT_NAMESPACE
