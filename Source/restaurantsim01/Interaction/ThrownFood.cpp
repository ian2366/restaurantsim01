#include "Interaction/ThrownFood.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Interaction/NeilItemVisuals.h"
#include "Systems/Customer.h"

AThrownFood::AThrownFood()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	RootComponent = Mesh;
}

AThrownFood* AThrownFood::Launch(UWorld* World, ERestaurantItem InItem, const FTransform& Start, ACustomer* InTarget, APawn* InThrower)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AThrownFood* Food = World->SpawnActor<AThrownFood>(AThrownFood::StaticClass(), Start, Params);
	if (!Food)
	{
		return nullptr;
	}
	Food->Item = InItem;
	Food->Target = InTarget;
	Food->Thrower = InThrower;
	UNeilItemVisuals::ApplyItemMesh(Food->Mesh, InItem, 12.f);
	return Food;
}
