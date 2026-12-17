#include "Interaction/FoodSplatComponent.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Systems/Customer.h"

namespace
{
	UStaticMesh* SphereMesh()
	{
		static TWeakObjectPtr<UStaticMesh> Cached;
		if (!Cached.IsValid())
		{
			Cached = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		}
		return Cached.Get();
	}

	// 頭的碰撞球中心到臉的表面（公分）。頭半徑 20，貼片放在表面上、厚度要跨過表面才看得到
	constexpr float Face = 21.f;
}

UFoodSplatComponent::UFoodSplatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

UFoodSplatComponent* UFoodSplatComponent::FindOrAdd(ACustomer* Customer)
{
	if (!IsValid(Customer))
	{
		return nullptr;
	}
	if (UFoodSplatComponent* Existing = Customer->FindComponentByClass<UFoodSplatComponent>())
	{
		return Existing;
	}
	UFoodSplatComponent* Splat = NewObject<UFoodSplatComponent>(Customer, TEXT("FoodSplat"));
	Splat->RegisterComponent();
	return Splat;
}

void UFoodSplatComponent::AddSplat(EFoodSplatKind Kind)
{
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	while (Splats.Num() >= Config->MaxSplats && Splats.Num() > 0)
	{
		RemoveSplat(0);
	}

	FSplat& S = Splats.AddDefaulted_GetRef();
	S.Kind = Kind;
	// 位置：X 往臉前、Y 往客人右邊、Z 往上；大小 (厚, 寬, 高) 公分
	switch (Kind)
	{
	case EFoodSplatKind::EggFace:
	{
		UMaterialInstanceDynamic* White = MakeMID(FLinearColor(1.f, 1.f, 0.96f));
		UMaterialInstanceDynamic* Yolk = MakeMID(FLinearColor(1.f, 0.72f, 0.08f));
		AddPart(S, White, FVector(Face, 0.f, -2.f), FVector(5.f, 15.f, 12.f), FRotator(0.f, 0.f, 12.f));
		AddPart(S, White, FVector(Face - 1.f, -6.f, -9.f), FVector(5.f, 3.f, 7.f));   // 往下流的一道
		AddPart(S, Yolk, FVector(Face + 2.f, 1.5f, -1.f), FVector(5.f, 5.5f, 5.f));
		break;
	}
	case EFoodSplatKind::RiceCoat:
	{
		UMaterialInstanceDynamic* Rice = MakeMID(FLinearColor(1.f, 1.f, 0.93f));
		AddPart(S, Rice, FVector(Face, 0.f, 0.f), FVector(5.f, 17.f, 13.f));
		FRandomStream R(42);
		for (int32 i = 0; i < 10; ++i)
		{
			const float A = R.FRandRange(0.f, 2.f * PI);
			const float D = R.FRandRange(0.f, 1.f);
			AddPart(S, Rice, FVector(Face + 2.f, FMath::Cos(A) * D * 9.f, FMath::Sin(A) * D * 7.f), FVector(2.f, 1.3f, 2.4f),
				FRotator(0.f, 0.f, R.FRandRange(-60.f, 60.f)));
		}
		break;
	}
	case EFoodSplatKind::Handprint:
	{
		UMaterialInstanceDynamic* Red = MakeMID(FLinearColor(0.88f, 0.12f, 0.12f));
		AddPart(S, Red, FVector(Face, 7.f, -4.f), FVector(4.f, 8.f, 7.f));
		for (int32 i = 0; i < 4; ++i)
		{
			const float T = i / 3.f;
			AddPart(S, Red, FVector(Face, 7.f + FMath::Lerp(-4.f, 4.f, T), 2.5f + 1.f * FMath::Sin(T * PI)), FVector(4.f, 2.f, 6.f),
				FRotator(0.f, 0.f, FMath::Lerp(18.f, -18.f, T)));
		}
		AddPart(S, Red, FVector(Face, 1.5f, -5.f), FVector(4.f, 2.f, 5.f), FRotator(0.f, 0.f, 60.f)); // 大拇指
		break;
	}
	case EFoodSplatKind::SauceDrip:
	{
		UMaterialInstanceDynamic* Sauce = MakeMID(FLinearColor(0.33f, 0.15f, 0.05f));
		AddPart(S, Sauce, FVector(4.f, 0.f, 20.f), FVector(17.f, 18.f, 6.f));            // 頭頂一攤
		AddPart(S, Sauce, FVector(Face - 2.f, -5.f, 8.f), FVector(5.f, 2.5f, 14.f));
		AddPart(S, Sauce, FVector(Face - 1.f, 1.f, 5.f), FVector(5.f, 2.5f, 18.f));
		AddPart(S, Sauce, FVector(Face - 2.f, 6.f, 9.f), FVector(5.f, 2.2f, 10.f));
		break;
	}
	case EFoodSplatKind::CoffeeSplash:
	{
		// 咖啡潑滿臉：一大片淺咖啡、中間深一點，往下滴三道，旁邊噴幾滴
		UMaterialInstanceDynamic* Light = MakeMID(FLinearColor(0.36f, 0.19f, 0.07f)); // 太淺會跟膚色混在一起
		UMaterialInstanceDynamic* Dark = MakeMID(FLinearColor(0.17f, 0.08f, 0.03f));
		AddPart(S, Light, FVector(Face, 0.f, 0.f), FVector(5.f, 20.f, 16.f));
		AddPart(S, Dark, FVector(Face + 1.f, 1.f, 1.f), FVector(4.f, 10.f, 8.f));
		AddPart(S, Light, FVector(Face - 1.f, -6.f, -11.f), FVector(4.f, 2.5f, 10.f));
		AddPart(S, Light, FVector(Face - 1.f, 1.f, -13.f), FVector(4.f, 2.5f, 13.f));
		AddPart(S, Light, FVector(Face - 1.f, 7.f, -10.f), FVector(4.f, 2.2f, 8.f));
		FRandomStream R(7);
		for (int32 i = 0; i < 5; ++i)
		{
			const float A = R.FRandRange(0.f, 2.f * PI);
			AddPart(S, Dark, FVector(Face - 1.f, FMath::Cos(A) * 13.f, FMath::Sin(A) * 10.f), FVector(3.f, 2.f, 2.f));
		}
		break;
	}
	}
	PlaceParts(S);
}

EFoodSplatKind UFoodSplatComponent::GetSplatKind(int32 Index) const
{
	return Splats.IsValidIndex(Index) ? Splats[Index].Kind : EFoodSplatKind::EggFace;
}

float UFoodSplatComponent::GetSplatOpacity(int32 Index) const
{
	if (!Splats.IsValidIndex(Index))
	{
		return 0.f;
	}
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	const float Left = Config->SplatLife - Splats[Index].Age;
	return Config->SplatFadeTime > 0.f ? FMath::Clamp(Left / Config->SplatFadeTime, 0.f, 1.f) : (Left > 0.f ? 1.f : 0.f);
}

int32 UFoodSplatComponent::GetSplatPartCount(int32 Index) const
{
	return Splats.IsValidIndex(Index) ? Splats[Index].Parts.Num() : 0;
}

UStaticMeshComponent* UFoodSplatComponent::GetSplatPart(int32 Index, int32 Part) const
{
	return Splats.IsValidIndex(Index) && Splats[Index].Parts.IsValidIndex(Part) ? Splats[Index].Parts[Part].Mesh.Get() : nullptr;
}

void UFoodSplatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const float Life = UFoodThrowConfig::Get()->SplatLife;
	for (int32 i = Splats.Num() - 1; i >= 0; --i)
	{
		Splats[i].Age += DeltaTime;
		if (Splats[i].Age >= Life)
		{
			RemoveSplat(i);
		}
	}
	for (int32 i = 0; i < Splats.Num(); ++i)
	{
		const float Opacity = GetSplatOpacity(i);
		for (const TWeakObjectPtr<UMaterialInstanceDynamic>& MID : Splats[i].MIDs)
		{
			if (MID.IsValid())
			{
				MID->SetScalarParameterValue(TEXT("Opacity"), Opacity);
			}
		}
		PlaceParts(Splats[i]);
	}
}

void UFoodSplatComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	while (Splats.Num() > 0)
	{
		RemoveSplat(Splats.Num() - 1);
	}
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UFoodSplatComponent::AddPart(FSplat& Splat, UMaterialInstanceDynamic* MID, const FVector& Offset, const FVector& Size, const FRotator& Rotation)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	// 不掛在 head 骨頭上（ian：骨頭帶 100 倍縮放），每幀自己算世界座標；不碰撞（不然縮很小時 Chaos 會報零質量）
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Owner);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(SphereMesh());
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	if (MID)
	{
		Mesh->SetMaterial(0, MID);
	}
	Mesh->RegisterComponent();

	FPart& P = Splat.Parts.AddDefaulted_GetRef();
	P.Mesh = Mesh;
	P.Offset = Offset;
	P.Size = Size;
	P.Rotation = Rotation;
}

UMaterialInstanceDynamic* UFoodSplatComponent::MakeMID(const FLinearColor& Color)
{
	UMaterialInterface* Base = UFoodThrowConfig::Get()->SplatMaterial.LoadSynchronous();
	if (!Base)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
	MID->SetVectorParameterValue(TEXT("Color"), Color);
	MID->SetScalarParameterValue(TEXT("Opacity"), 1.f);
	if (Splats.Num() > 0)
	{
		Splats.Last().MIDs.Add(MID);
	}
	return MID;
}

void UFoodSplatComponent::PlaceParts(const FSplat& Splat) const
{
	const ACustomer* Customer = Cast<ACustomer>(GetOwner());
	if (!Customer)
	{
		return;
	}
	const FVector Head = Customer->HeadHitBox ? Customer->HeadHitBox->GetComponentLocation() : Customer->GetActorLocation();
	const FQuat Facing = FRotator(0.f, Customer->GetActorRotation().Yaw, 0.f).Quaternion();
	for (const FPart& P : Splat.Parts)
	{
		if (UStaticMeshComponent* Mesh = P.Mesh.Get())
		{
			// BasicShapes/Sphere 直徑 100 cm
			Mesh->SetWorldTransform(FTransform(Facing * P.Rotation.Quaternion(), Head + Facing.RotateVector(P.Offset), P.Size / 100.f));
		}
	}
}

void UFoodSplatComponent::RemoveSplat(int32 Index)
{
	if (!Splats.IsValidIndex(Index))
	{
		return;
	}
	for (const FPart& P : Splats[Index].Parts)
	{
		if (UStaticMeshComponent* Mesh = P.Mesh.Get())
		{
			Mesh->DestroyComponent();
		}
	}
	Splats.RemoveAt(Index);
}
