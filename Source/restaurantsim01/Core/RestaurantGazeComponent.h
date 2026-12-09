// 凝視（Gaze）核心元件（組長維護）。docs/PLAN.md 6.2：用頭部朝向鎖定物件，停留約 1 秒觸發，雙手可以一直拿著東西。
//
// 掛在玩家身上（BP_RestaurantPawn）。沒有掛的話，URestaurantPlayerInputComponent 會在 BeginPlay 自動加一個。
// 每幀從相機（頭）往前打一條 Visibility 射線，打到實作 IRestaurantGazeTarget 的元件或 Actor 就開始計時，
// 看滿停留時間觸發一次 OnGazeTriggered；要再觸發，視線得先移開。
//
// 畫面正中央有一個小圓點（準心），凝視時會變大、變綠，看滿就是最大。
// UI（kuoyc）想做進度圈：讀 GetGazeProgress()（0～1）和 GetGazeText()，或綁 OnGazeTargetChanged。
// 沒有頭盔時（電腦測試模式）滑鼠轉視角也一樣能凝視。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RestaurantGazeComponent.generated.h"

class UCameraComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRestaurantGazeTargetChanged, UObject*, NewTarget);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRestaurantGazeTriggered, UObject*, Target);

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantGazeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URestaurantGazeComponent();

	/** 預設要看幾秒才觸發（目標可以用 GetGazeDwellTime 自己指定） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze", meta = (ClampMin = "0.05"))
	float DefaultDwellTime = 1.f;

	/** 視線最遠距離（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze", meta = (ClampMin = "10"))
	float MaxDistance = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	/** 顯示畫面中央的準心 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	bool bShowReticle = true;

	/** 準心離眼睛多遠（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	float ReticleDistance = 100.f;

	/** 準心直徑（公分）：沒在凝視 / 看滿 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	float ReticleIdleSize = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	float ReticleFullSize = 2.f;

	/** 凝視目標改變（nullptr = 沒在看任何東西） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Gaze")
	FOnRestaurantGazeTargetChanged OnGazeTargetChanged;

	/** 看滿停留時間，目標已經收到 OnGazeTriggered */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Gaze")
	FOnRestaurantGazeTriggered OnGazeTriggered;

	/** 目前凝視的目標（實作 IRestaurantGazeTarget 的元件或 Actor），沒有則 nullptr */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Gaze")
	UObject* GetGazeTarget() const { return CurrentTarget.Get(); }

	/** 目前凝視目標所在的 Actor */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Gaze")
	AActor* GetGazeTargetActor() const;

	/** 0～1：看了多久 / 要看多久；觸發後維持 1，沒在看是 0 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Gaze")
	float GetGazeProgress() const;

	/** 目前目標的提示文字 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Gaze")
	FText GetGazeText() const;

	/**
	 * Target 已經用別的方式觸發了（例如光線＋扳機按凝視按鈕）：這次凝視不會再觸發一次，
	 * 進度維持滿的；視線移開再看才會重新計時。Target 不是目前凝視的目標時什麼都不做。
	 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Gaze")
	void MarkTriggered(UObject* Target);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UObject* FindGazeTarget(const FHitResult& Hit) const;
	void SetTarget(UObject* NewTarget);
	float GetCurrentDwellTime() const;
	void UpdateReticle();
	bool IsLocallyControlled() const;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Reticle;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ReticleMaterial;

	TWeakObjectPtr<UObject> CurrentTarget;
	float Elapsed = 0.f;
	bool bTriggered = false;
};
