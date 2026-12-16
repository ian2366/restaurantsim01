// 手部光線（組長維護）。掛在右手的 MotionControllerRightAim 底下。
// 每幀往前方打一條射線，指到實作 IRestaurantInteractable 的東西就記為「目前指著的物件」，
// 按扳機時由 URestaurantPlayerInputComponent 呼叫 TryInteract。
// 實作介面的可以是 Actor（客人、水槽）或元件（凝視按鈕，#30）；先找打到的元件，再找 Actor。
// 暫停中也會更新，但只認勾了 Tick Even When Paused 的 Actor（暫停選單），跟凝視一樣。

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantPointerComponent.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRestaurantHoverChanged, AActor*, HoveredActor);

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantPointerComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	URestaurantPointerComponent();

	/** 光線最遠距離（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Pointer", meta = (ClampMin = "10"))
	float MaxDistance = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Pointer")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	/** 顯示光線 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Pointer")
	bool bShowBeam = true;

	/** 光線粗細（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Pointer", meta = (ClampMin = "0.05"))
	float BeamThickness = 0.5f;

	/** 指到的可互動物件改變時觸發（UI 可以顯示互動文字） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Pointer")
	FOnRestaurantHoverChanged OnHoverChanged;

	/** 目前指著的可互動 Actor；沒有、或指著的是元件（凝視按鈕）則為 nullptr */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Pointer")
	AActor* GetHoveredActor() const { return HoveredActor.Get(); }

	/** 目前指著的可互動物件（實作 IRestaurantInteractable 的 Actor 或元件）；沒有則為 nullptr */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Pointer")
	UObject* GetHoveredTarget() const { return HoveredTarget.Get(); }

	/** 目前指著的物件所在的 Actor（指著元件時是元件的 Owner） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Pointer")
	AActor* GetHoveredTargetActor() const;

	/** 目前指著的物件顯示的互動文字 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Pointer")
	FText GetHoveredInteractionText(ERestaurantItem HeldItem) const;

	/**
	 * 對目前指著的物件互動。
	 * @param bOutInteracted 真的有互動才是 true（沒指到東西、或 CanInteract 回傳 false 都是 false）
	 * @return 互動後手上應該拿的東西（沒互動則原樣回傳 HeldItem）
	 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Pointer")
	ERestaurantItem TryInteract(APawn* InstigatorPawn, ERestaurantItem HeldItem, bool& bOutInteracted);

	/** 從打到／碰到的元件找可互動的東西：先找元件和同一個 Actor 裡的父元件，再找 Actor 和它的 Attach Parent；沒有回傳 nullptr */
	static UObject* FindInteractable(USceneComponent* HitComponent);

	/** Pawn 拿著物品欄選到的東西跟 Target 互動，結果放回同一格（光線、用手抓都走這裡）。真的有互動回傳 true */
	static bool InteractWith(UObject* Target, APawn* Pawn);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UObject* FindInteractableTarget(const FHitResult& Hit) const;

	TWeakObjectPtr<AActor> HoveredActor;
	TWeakObjectPtr<UObject> HoveredTarget;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Beam;

	void UpdateBeam(float Length);
};
