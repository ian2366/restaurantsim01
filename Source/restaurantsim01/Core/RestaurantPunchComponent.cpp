#include "Core/RestaurantPunchComponent.h"

#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

URestaurantPunchComponent::URestaurantPunchComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	InitSphereRadius(8.f);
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

	const FVector Location = GetComponentLocation();
	if (bHasLastLocation && DeltaTime > KINDA_SMALL_NUMBER)
	{
		HandSpeed = FVector::Dist(Location, LastLocation) / DeltaTime;
	}
	LastLocation = Location;
	bHasLastLocation = true;
}

void URestaurantPunchComponent::HandleBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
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
