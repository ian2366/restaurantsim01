#include "Interaction/ThrownFood.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Interaction/FoodThrowRules.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/FoodSplatComponent.h"
#include "Interaction/FoodThrowSubsystem.h"
#include "Interaction/NeilBurstComponent.h"
#include "Interaction/NeilItemVisuals.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInterface.h"
#include "Systems/Customer.h"

namespace
{
	constexpr float FoodSize = 12.f;        // 飛行中的食材最長邊（跟手上拿的一樣）
	constexpr float FaceForward = 15.f;     // 頭的碰撞球中心往臉的方向
	constexpr float LifeAfterHit = 1.2f;    // 砸中後 666 和粒子演完就消失
	constexpr float BounceLife = 1.f;       // 肉彈開後多久消失
	constexpr float PopRise = 25.f;         // 666 往上飄幾公分
	const FColor PopColor(255, 165, 0);     // 金黃（偏橘，打光後才不會變白）
	constexpr float SplashSize = 9.f;       // 潑出去的那團咖啡（公分）
	constexpr float TrailEvery = 0.025f;    // 水花多久噴一顆
	constexpr int32 TrailPool = 12;

	/** 隨機挑一個迷因音效，不跟上一次一樣（所有丟出去的蛋共用「上一次」） */
	USoundBase* PickMemeSound(const TArray<TSoftObjectPtr<USoundBase>>& Sounds)
	{
		static int32 LastIndex = INDEX_NONE;
		if (Sounds.Num() == 0)
		{
			return nullptr;
		}
		int32 Index = FMath::RandRange(0, Sounds.Num() - 1);
		if (Sounds.Num() > 1 && Index == LastIndex)
		{
			Index = (Index + FMath::RandRange(1, Sounds.Num() - 1)) % Sounds.Num();
		}
		LastIndex = Index;
		return Sounds[Index].LoadSynchronous();
	}

	UStaticMesh* GetSphere()
	{
		static TWeakObjectPtr<UStaticMesh> Cached;
		if (!Cached.IsValid())
		{
			Cached = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		}
		return Cached.Get();
	}
}

AThrownFood::AThrownFood()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	Mesh->SetCastShadow(false);

	// 666：不跟著食材動（肉會彈開），自己算位置
	PopText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("PopText"));
	PopText->SetupAttachment(Root);
	PopText->SetUsingAbsoluteLocation(true);
	PopText->SetUsingAbsoluteRotation(true);
	PopText->SetUsingAbsoluteScale(true);
	PopText->SetText(FText::FromString(TEXT("666")));
	PopText->SetTextRenderColor(PopColor);
	PopText->SetWorldSize(10.f);
	PopText->SetHorizontalAlignment(EHTA_Center);
	PopText->SetVerticalAlignment(EVRTA_TextCenter);
	PopText->SetCastShadow(false);
	PopText->SetVisibility(false);
}

AThrownFood* AThrownFood::Launch(UWorld* World, ERestaurantItem InItem, const FTransform& Start, ACustomer* InTarget, APawn* InThrower, bool bInHurts)
{
	const FFoodThrowStyle* InStyle = UFoodThrowConfig::Get()->FindStyle(InItem);
	if (!World || !InStyle)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AThrownFood* Food = World->SpawnActor<AThrownFood>(AThrownFood::StaticClass(), FTransform(Start.GetRotation(), Start.GetLocation()), Params);
	if (!Food)
	{
		return nullptr;
	}
	Food->Item = InItem;
	Food->Style = *InStyle;
	Food->Rule = UFoodThrowConfig::Get()->GetHitRule(InItem);
	Food->Target = InTarget;
	Food->Thrower = InThrower;
	Food->bHurts = bInHurts;
	Food->StartLocation = Start.GetLocation();
	Food->StartRotation = Start.Rotator();
	Food->AimPoint = GetFacePoint(InTarget);
	if (InStyle->bSplash)
	{
		// 咖啡：杯子不飛出去，飛的是一團咖啡（往前拉長一點）
		Food->Mesh->SetStaticMesh(GetSphere());
		Food->Mesh->SetRelativeScale3D(FVector(1.4f, 1.f, 0.8f) * (SplashSize / 100.f));
		if (UMaterialInterface* SplatMat = UFoodThrowConfig::Get()->SplatMaterial.LoadSynchronous())
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(SplatMat, Food);
			MID->SetVectorParameterValue(TEXT("Color"), InStyle->BurstColor);
			MID->SetScalarParameterValue(TEXT("Opacity"), 1.f);
			Food->Mesh->SetMaterial(0, MID);
		}
		Food->SetActorRotation((Food->AimPoint - Food->StartLocation).Rotation());
		Food->StartRotation = Food->GetActorRotation();
	}
	else
	{
		UNeilItemVisuals::ApplyItemMesh(Food->Mesh, InItem, FoodSize);
	}

	if (UMaterialInterface* BurstMat = UFoodThrowConfig::Get()->BurstMaterial.LoadSynchronous())
	{
		Food->Burst = UNeilBurstComponent::Create(Food, BurstMat, FMath::Max(InStyle->BurstCount, 1), TEXT("Burst"));
		Food->Burst->SetColor(InStyle->BurstColor);
		if (InStyle->bSplash)
		{
			Food->Trail = UNeilBurstComponent::Create(Food, BurstMat, TrailPool, TEXT("Trail"));
			Food->Trail->SetColor(InStyle->BurstColor);
		}
	}
	return Food;
}

FVector AThrownFood::GetFacePoint(const ACustomer* Customer)
{
	if (!IsValid(Customer))
	{
		return FVector::ZeroVector;
	}
	const FVector Head = Customer->HeadHitBox ? Customer->HeadHitBox->GetComponentLocation() : Customer->GetActorLocation();
	return Head + UFoodSplatComponent::GetFaceRotation(Customer).GetForwardVector() * FaceForward; // 跟臉上痕跡同一個方向（低頭時也砸在臉上）
}

float AThrownFood::GetFlightAlpha() const
{
	return Style.FlightTime > 0.f ? FMath::Clamp(Time / Style.FlightTime, 0.f, 1.f) : 1.f;
}

int32 AThrownFood::GetBurstLiveCount() const
{
	return (Burst ? Burst->GetLiveCount() : 0) + (Trail ? Trail->GetLiveCount() : 0);
}

void AThrownFood::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bHit)
	{
		Time += DeltaSeconds;
		if (const ACustomer* Customer = Target.Get(); IsValid(Customer))
		{
			AimPoint = GetFacePoint(Customer); // 客人會動（吃飯時頭往前傾），一路追著臉
		}
		const float A = GetFlightAlpha();
		const FVector Prev = GetActorLocation();
		const FVector Pos = FMath::Lerp(StartLocation, AimPoint, A); // 直線飛到臉上
		if (Style.bSplash)
		{
			// 咖啡：順著飛的方向，後面一路掉水花
			const FVector Dir = (Pos - Prev).GetSafeNormal();
			SetActorLocationAndRotation(Pos, Dir.IsNearlyZero() ? GetActorRotation() : Dir.Rotation());
			TrailTimer += DeltaSeconds;
			while (Trail && TrailTimer >= TrailEvery)
			{
				TrailTimer -= TrailEvery;
				Trail->Emit(Pos - Dir * 4.f, FMath::VRand() * 30.f - Dir * 40.f, FMath::FRandRange(2.f, 3.5f), 0.8f,
					FMath::FRandRange(0.25f, 0.4f), 500.f, 1.f, 1.f);
			}
		}
		else
		{
			SetActorLocationAndRotation(Pos, StartRotation + Style.SpinPerSecond * Time);
		}
		if (A >= 1.f)
		{
			Hit();
		}
		return;
	}

	TimeSinceHit += DeltaSeconds;
	if (Style.bBounceOff && Mesh->IsVisible())
	{
		BounceVelocity.Z -= 980.f * DeltaSeconds;
		AddActorWorldOffset(BounceVelocity * DeltaSeconds);
		AddActorWorldRotation(Style.SpinPerSecond * DeltaSeconds);
		if (TimeSinceHit >= BounceLife)
		{
			Mesh->SetVisibility(false);
		}
	}
	UpdatePop(DeltaSeconds);
	if (TimeSinceHit >= LifeAfterHit)
	{
		Destroy();
	}
}

void AThrownFood::Hit()
{
	bHit = true;
	ImpactLocation = AimPoint;
	SetActorLocation(AimPoint);

	const FVector Viewer = GetViewerLocation();
	const FVector ToViewer = (Viewer - AimPoint).GetSafeNormal();

	if (Style.bBounceOff)
	{
		// 肉：啪一聲往回彈、掉到地上
		BounceVelocity = FVector(ToViewer.X, ToViewer.Y, 0.f).GetSafeNormal() * 180.f + FVector(0.f, 0.f, 220.f);
	}
	else
	{
		Mesh->SetVisibility(false);
	}

	if (Burst)
	{
		for (int32 i = 0; i < Style.BurstCount; ++i)
		{
			const FVector Dir = (FMath::VRand() + ToViewer * 0.6f + FVector(0.f, 0.f, 0.4f)).GetSafeNormal();
			Burst->Emit(AimPoint, Dir * FMath::FRandRange(120.f, 260.f), FMath::FRandRange(3.f, 5.f), 1.2f,
				FMath::FRandRange(0.45f, 0.7f), 600.f, 1.5f, 1.f);
		}
	}

	if (ACustomer* Customer = Target.Get(); IsValid(Customer))
	{
		if (UFoodSplatComponent* Splat = UFoodSplatComponent::FindOrAdd(Customer))
		{
			Splat->AddSplat(Style.SplatKind);
		}
	}
	HurtTarget();

	if (Style.HitSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Style.HitSound, AimPoint);
	}
	PlayedMeme = PickMemeSound(Rule.MemeSounds);
	if (PlayedMeme)
	{
		UGameplayStatics::PlaySoundAtLocation(this, PlayedMeme, AimPoint);
	}
	if (Style.RumbleStrength > 0.f)
	{
		if (APlayerController* PC = Thrower.IsValid() ? Cast<APlayerController>(Thrower->GetController()) : nullptr)
		{
			PC->PlayDynamicForceFeedback(Style.RumbleStrength, 0.12f, false, false, true, true);
		}
	}

	// 666（蛋是 -1）：在臉旁邊（從玩家看過去的右邊）；蛋連續砸時隨機散開，排成一串 -1 -1 -1
	const FVector Right = FVector::CrossProduct(FVector::UpVector, -ToViewer).GetSafeNormal();
	PopBase = AimPoint + Right * 25.f + FVector(0.f, 0.f, 12.f);
	if (Rule.PopScatter > 0.f)
	{
		PopBase += Right * FMath::FRandRange(-0.4f, 1.f) * Rule.PopScatter + FVector(0.f, 0.f, FMath::FRandRange(-1.f, 1.f) * Rule.PopScatter);
	}
	PopText->SetText(FText::FromString(Rule.PopText));
	PopText->SetTextRenderColor(Rule.PopColor);
	PopText->SetVisibility(true);
	UpdatePop(0.f);
}

void AThrownFood::HurtTarget()
{
	ACustomer* Customer = Target.Get();
	if (!bHurts || !IsValid(Customer) || Customer->IsDead())
	{
		return;
	}
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	// 先減耐心再扣血：扣血可能把客人打倒（打倒後就不用管耐心了）。蛋不減耐心
	if (Rule.bScalesPatience && Config->PatienceScale < 1.f)
	{
		FFoodThrowRules::ScalePatience(Customer, Config->PatienceScale);
	}
	if (Rule.Damage > 0.f)
	{
		AController* ThrowerController = Thrower.IsValid() ? Thrower->GetController() : nullptr;
		Customer->TakeDamage(Rule.Damage, FDamageEvent(), ThrowerController, this);
	}
}

void AThrownFood::UpdatePop(float DeltaSeconds)
{
	const float T = TimeSinceHit;
	float Scale = 1.f;
	if (T < 0.1f)
	{
		Scale = 1.2f * T / 0.1f;                       // 彈出來
	}
	else if (T < 0.15f)
	{
		Scale = FMath::Lerp(1.2f, 1.f, (T - 0.1f) / 0.05f);
	}
	else if (T > LifeAfterHit - 0.25f)
	{
		Scale = FMath::Max((LifeAfterHit - T) / 0.25f, 0.f); // 最後縮掉（文字材質不能半透明）
	}
	const FVector Pos = PopBase + FVector(0.f, 0.f, PopRise * FMath::Min(T, 1.f));
	PopText->SetWorldLocation(Pos);
	PopText->SetWorldRotation((GetViewerLocation() - Pos).Rotation());
	PopText->SetWorldScale3D(FVector(FMath::Max(Scale, 0.001f)));
}

FVector AThrownFood::GetViewerLocation() const
{
	return Thrower.IsValid() ? UFoodThrowSubsystem::GetViewerLocation(Thrower.Get()) : StartLocation;
}
