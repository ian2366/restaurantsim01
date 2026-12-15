#include "Interaction/FoodThrowRules.h"

#include "Components/ActorComponent.h"
#include "EngineUtils.h"
#include "Interaction/AssemblyStation.h"
#include "Systems/Customer.h"

bool FFoodThrowRules::IsThrowable(ERestaurantItem Item)
{
	switch (Item)
	{
	case ERestaurantItem::Egg:
	case ERestaurantItem::Rice:
	case ERestaurantItem::Meat:
	case ERestaurantItem::Sauce:
		return true;
	default:
		return false;
	}
}

namespace
{
	ACustomer* AsLiveCustomer(UObject* Object)
	{
		if (const UActorComponent* Comp = Cast<UActorComponent>(Object))
		{
			Object = Comp->GetOwner();
		}
		ACustomer* Customer = Cast<ACustomer>(Object);
		return IsValid(Customer) && !Customer->IsDead() ? Customer : nullptr;
	}
}

ACustomer* FFoodThrowRules::ResolveTarget(UObject* PointerHovered, AActor* GazeActor)
{
	if (PointerHovered)
	{
		// 雷射指著東西時就以雷射為準（指著別的東西 = 不是要砸客人）
		return AsLiveCustomer(PointerHovered);
	}
	return AsLiveCustomer(GazeActor);
}

bool FFoodThrowRules::IsInFrontOf(const AAssemblyStation* Station, const FVector& ViewerLoc, float FrontDepth, float SideMargin)
{
	if (!IsValid(Station))
	{
		return false;
	}
	const FBox Bounds = Station->CalculateComponentsBoundingBoxInLocalSpace(true);
	if (!Bounds.IsValid)
	{
		return false;
	}
	const FVector Local = Station->GetActorTransform().InverseTransformPositionNoScale(ViewerLoc);
	return Local.X >= Bounds.Max.X && Local.X <= Bounds.Max.X + FrontDepth
		&& Local.Y >= Bounds.Min.Y - SideMargin && Local.Y <= Bounds.Max.Y + SideMargin;
}

bool FFoodThrowRules::IsBlockedByAssembly(const UWorld* World, const FVector& ViewerLoc, float FrontDepth, float SideMargin)
{
	if (!World)
	{
		return false;
	}
	for (TActorIterator<AAssemblyStation> It(World); It; ++It)
	{
		if (IsInFrontOf(*It, ViewerLoc, FrontDepth, SideMargin))
		{
			return true;
		}
	}
	return false;
}
