#include "Core/RestaurantPunchComponent.h"

#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

URestaurantPunchComponent::URestaurantPunchComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	InitSphereRadius(15.f); // 比真的拳頭大一圈：VR 沒有觸感，太小會明明碰到卻打不到（#60）
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionObjectType(ECC_WorldDynamic);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	SetGenerateOverlapEvents(true);
	SetHiddenInGame(true);
	SetCanEverAffectNavigation(false);
}

void URestaurantPunchComponent::BeginPlay()
{
	Super::BeginPlay();
	OnComponentBeginOverlap.AddDynamic(this, &URestaurantPunchComponent::HandleBeginOverlap);
}

void URestaurantPunchComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const FTransform OwnerSpace = GetOwnerSpace();
	const FVector World = GetComponentLocation();
	const FVector Location = OwnerSpace.InverseTransformPosition(World);
	const bool bHadLastLocation = bHasLastLocation;
	const FVector PreviousWorld = OwnerSpace.TransformPosition(LastLocation);
	if (bHadLastLocation && DeltaTime > KINDA_SMALL_NUMBER)
	{
		HandSpeed = FVector::Dist(World, PreviousWorld) / DeltaTime;
	}
	LastLocation = Location;
	bHasLastLocation = true;

	// 只靠「剛碰到的那一下」會漏掉：手已經在客人身上再揮、慢慢伸進去才加速（#60）。
	// 所以揮得夠快時每幀檢查手這一幀掃過的地方；重複傷害由 Cooldown 擋
	if (!bHadLastLocation || HandSpeed < MinPunchSpeed || !GetWorld())
	{
		return;
	}
	TArray<FHitResult> Hits;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantPunch), false, GetOwner());
	GetWorld()->SweepMultiByChannel(Hits, PreviousWorld, World, FQuat::Identity, GetCollisionObjectType(),
		FCollisionShape::MakeSphere(GetScaledSphereRadius()), Params, FCollisionResponseParams(GetCollisionResponseToChannels()));
	for (const FHitResult& Hit : Hits)
	{
		TryPunch(Hit.GetActor());
	}
}

FTransform URestaurantPunchComponent::GetOwnerSpace() const
{
	const AActor* Owner = GetOwner();
	return Owner && Owner->GetRootComponent() != this ? Owner->GetActorTransform() : FTransform::Identity;
}

void URestaurantPunchComponent::HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	TryPunch(OtherActor);
}

void URestaurantPunchComponent::TryPunch(AActor* OtherActor)
{
	AActor* Owner = GetOwner();
	if (!OtherActor || OtherActor == Owner || !OtherActor->CanBeDamaged())
	{
		return;
	}
	if (bOnlyHitPawns && !OtherActor->IsA<APawn>())
	{
		return;
	}
	if (HandSpeed < MinPunchSpeed)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (const double* Last = LastHitTime.Find(OtherActor); Last && Now - *Last < Cooldown)
	{
		return;
	}
	LastHitTime.Add(OtherActor, Now);

	APawn* OwnerPawn = Cast<APawn>(Owner);
	UGameplayStatics::ApplyDamage(OtherActor, Damage, OwnerPawn ? OwnerPawn->GetController() : nullptr, Owner, UDamageType::StaticClass());
	OnPunch.Broadcast(OtherActor, HandSpeed);
}
