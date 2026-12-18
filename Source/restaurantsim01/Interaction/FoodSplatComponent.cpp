#include "Interaction/FoodSplatComponent.h"

#include "AnimationRuntime.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/SkinnedAsset.h"
#include "Interaction/FoodSplatTextures.h"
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

	constexpr float SphereMeshRadius = 50.f; // BasicShapes/Sphere 直徑 100 cm
}

float UFoodSplatComponent::GetPictureHalfWidth(EFoodSplatKind Kind)
{
	switch (Kind)
	{
	case EFoodSplatKind::EggFace: return 13.f;
	case EFoodSplatKind::RiceCoat: return 11.f;
	case EFoodSplatKind::Handprint: return 12.f;
	case EFoodSplatKind::SauceDrip: return 14.f;
	case EFoodSplatKind::CoffeeSplash: return 15.f;
	default: return 13.f;
	}
}

UFoodSplatComponent::UFoodSplatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork; // 動畫算完頭的位置之後才擺貼花，才不會慢一幀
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
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	FSplat& S = Splats.AddDefaulted_GetRef();
	S.Kind = Kind;

	// 不掛在 head 骨頭上（ian：骨頭帶 100 倍縮放），每幀自己算世界座標；不碰撞、不投影子
	UStaticMeshComponent* Shell = NewObject<UStaticMeshComponent>(Owner);
	Shell->SetMobility(EComponentMobility::Movable);
	Shell->SetStaticMesh(SphereMesh());
	Shell->SetCollisionProfileName(TEXT("NoCollision"));
	Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shell->SetCastShadow(false);
	Shell->SetUsingAbsoluteLocation(true);
	Shell->SetUsingAbsoluteRotation(true);
	Shell->SetUsingAbsoluteScale(true);
	Shell->SetTranslucentSortPriority(++NextSortOrder); // 後砸的蓋在上面
	if (UMaterialInterface* Base = Config->SplatShellMaterial.LoadSynchronous())
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
		MID->SetTextureParameterValue(TEXT("Splat"), FFoodSplatTextures::Get(Kind));
		// 材質用球的本地座標（半徑 50）投影，所以寬度也換成本地單位
		MID->SetScalarParameterValue(TEXT("Width"), GetPictureHalfWidth(Kind) * SphereMeshRadius / ShellRadius);
		MID->SetScalarParameterValue(TEXT("Opacity"), 1.f);
		Shell->SetMaterial(0, MID);
		S.MID = MID;
	}
	Shell->RegisterComponent();
	S.Shell = Shell;
	PlaceShell(S);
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

UStaticMeshComponent* UFoodSplatComponent::GetSplatShell(int32 Index) const
{
	return Splats.IsValidIndex(Index) ? Splats[Index].Shell.Get() : nullptr;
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
		if (UMaterialInstanceDynamic* MID = Splats[i].MID.Get())
		{
			MID->SetScalarParameterValue(TEXT("Opacity"), GetSplatOpacity(i));
		}
		PlaceShell(Splats[i]);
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

FQuat UFoodSplatComponent::GetFaceRotation(const ACustomer* Customer)
{
	if (!IsValid(Customer))
	{
		return FQuat::Identity;
	}
	const FQuat Yaw = FRotator(0.f, Customer->GetActorRotation().Yaw, 0.f).Quaternion();
	const USkeletalMeshComponent* Body = Customer->GetMesh();
	const USkinnedAsset* Asset = Body ? Body->GetSkinnedAsset() : nullptr;
	const int32 Bone = Asset ? Asset->GetRefSkeleton().FindBoneIndex(TEXT("head")) : INDEX_NONE;
	if (Bone == INDEX_NONE || Body->GetComponentSpaceTransforms().Num() == 0)
	{
		return Yaw;
	}
	// 預設姿勢（沒有動畫）時臉朝客人正前方。現在的頭 = 預設姿勢的頭再轉 Delta，臉也跟著轉 Delta
	// 身體模型掛在客人上的角度用類別預設值（藍圖裡設的），不用現在的（現在的可能被動畫或其他程式轉過）
	const ACustomer* Defaults = Customer->GetClass()->GetDefaultObject<ACustomer>();
	const FQuat MeshRest = Defaults && Defaults->GetMesh() ? Defaults->GetMesh()->GetRelativeRotation().Quaternion() : Body->GetRelativeRotation().Quaternion();
	const FQuat Ref = Customer->GetActorQuat() * MeshRest * FAnimationRuntime::GetComponentSpaceTransformRefPose(Asset->GetRefSkeleton(), Bone).GetRotation();
	const FQuat Now = Body->GetBoneQuaternion(TEXT("head"), EBoneSpaces::WorldSpace);
	return ((Now * Ref.Inverse()) * Customer->GetActorQuat()).GetNormalized();
}

void UFoodSplatComponent::PlaceShell(const FSplat& Splat) const
{
	const ACustomer* Customer = Cast<ACustomer>(GetOwner());
	UStaticMeshComponent* Shell = Splat.Shell.Get();
	if (!Customer || !Shell)
	{
		return;
	}
	const FVector Head = Customer->HeadHitBox ? Customer->HeadHitBox->GetComponentLocation() : Customer->GetActorLocation();
	// 球的本地 X = 臉正前方（材質只在 X > 0 那半邊畫）、Y = 客人右邊、Z = 上
	Shell->SetWorldTransform(FTransform(GetFaceRotation(Customer), Head, FVector(ShellRadius / SphereMeshRadius)));
}

void UFoodSplatComponent::RemoveSplat(int32 Index)
{
	if (!Splats.IsValidIndex(Index))
	{
		return;
	}
	if (UStaticMeshComponent* Shell = Splats[Index].Shell.Get())
	{
		Shell->DestroyComponent();
	}
	Splats.RemoveAt(Index);
}
