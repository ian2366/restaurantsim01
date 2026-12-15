// 丟出去的食材（neil）：飛向客人的臉，砸中後噴粒子、跳 666、在臉上留痕跡。客人本身沒有任何反應。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantTypes.h"
#include "ThrownFood.generated.h"

class ACustomer;
class APawn;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS(NotBlueprintable)
class RESTAURANTSIM01_API AThrownFood : public AActor
{
	GENERATED_BODY()

public:
	AThrownFood();

	static AThrownFood* Launch(UWorld* World, ERestaurantItem Item, const FTransform& Start, ACustomer* Target, APawn* Thrower);

	ERestaurantItem GetItem() const { return Item; }

protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	ERestaurantItem Item = ERestaurantItem::None;
	TWeakObjectPtr<ACustomer> Target;
	TWeakObjectPtr<APawn> Thrower;
};
