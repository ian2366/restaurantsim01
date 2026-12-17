#include "Interaction/FoodThrowRules.h"

#include "Components/ActorComponent.h"
#include "EngineUtils.h"
#include "Interaction/AssemblyStation.h"
#include "Systems/Customer.h"
#include "UObject/UnrealType.h"

bool FFoodThrowRules::IsThrowable(ERestaurantItem Item)
{
	switch (Item)
	{
	case ERestaurantItem::Egg:
	case ERestaurantItem::Rice:
	case ERestaurantItem::Meat:
	case ERestaurantItem::Sauce:
	case ERestaurantItem::Coffee: // 用潑的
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

bool FFoodThrowRules::ScalePatience(ACustomer* Customer, float Factor)
{
	if (!IsValid(Customer))
	{
		return false;
	}
	UFunction* Function = Customer->FindFunction(TEXT("ScalePatience"));
	if (!Function)
	{
		return false;
	}
	// 只接受「一個 float 或 double 參數」（有沒有回傳值都可以），其他寫法不呼叫，免得塞錯記憶體
	FNumericProperty* Param = nullptr;
	for (TFieldIterator<FProperty> It(Function); It && (It->PropertyFlags & CPF_Parm); ++It)
	{
		if (It->HasAnyPropertyFlags(CPF_ReturnParm))
		{
			continue;
		}
		FNumericProperty* Numeric = CastField<FNumericProperty>(*It);
		if (Param || !Numeric || !Numeric->IsFloatingPoint() || It->HasAnyPropertyFlags(CPF_OutParm))
		{
			return false;
		}
		Param = Numeric;
	}
	if (!Param)
	{
		return false;
	}
	uint8* Params = static_cast<uint8*>(FMemory_Alloca(FMath::Max<int32>(Function->ParmsSize, 1)));
	FMemory::Memzero(Params, Function->ParmsSize);
	Param->SetFloatingPointPropertyValue(Param->ContainerPtrToValuePtr<void>(Params), static_cast<double>(Factor));
	Customer->ProcessEvent(Function, Params);
	return true;
}
