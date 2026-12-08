// 「拿到東西」的飛入動畫（neil 維護）：純視覺，物品欄早就已經更新了。
//
// 流程：從起點彈出來（放大、往上跳、轉一圈）→ 停一下 → 呈弧線飛向玩家視線下方並縮小 → 消失。
// 用法：AItemFlyout::Spawn(this, 物品, 起點, 玩家 Pawn)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantTypes.h"
#include "ItemFlyout.generated.h"

class UStaticMeshComponent;

UCLASS(NotBlueprintable)
class RESTAURANTSIM01_API AItemFlyout : public AActor
{
	GENERATED_BODY()

public:
	AItemFlyout();

	/** 在 From 彈出 Item 的模型並飛向 Pawn；沒有模型就不生成，回傳 nullptr */
	static AItemFlyout* Spawn(UObject* WorldContext, ERestaurantItem Item, const FVector& From, APawn* Pawn, float Size = 14.f);

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** 彈出（秒） */
	float PopDuration = 0.22f;
	/** 彈出後停住（秒） */
	float HoldDuration = 0.18f;
	/** 飛向玩家（秒） */
	float FlyDuration = 0.38f;
	/** 飛到幾成才開始縮小（0~1） */
	float ShrinkStart = 0.65f;

private:
	FVector GetTarget() const;

	TWeakObjectPtr<APawn> TargetPawn;
	FVector StartLocation = FVector::ZeroVector;
	FVector FlyStart = FVector::ZeroVector;
	float BaseScale = 1.f;
	float Age = 0.f;
};
