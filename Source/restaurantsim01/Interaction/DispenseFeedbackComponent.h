// 「拿到東西」的出貨動畫（neil 維護）：冰箱、咖啡機用。
//
// Glow Gaze Button 看滿觸發時（東西已經放進物品欄了），如果 Actor 上有這個元件就交給它演：
//   1. 整台機器「打嗝」：壓扁再彈回（Wobble）
//   2. 倒的過程（PourDuration > 0，咖啡機）：
//        - Tag「DuringPour」的元件只在倒的時候出現（咖啡流）
//        - Tag「Fill」的元件從 FillOffset 慢慢升回原位（杯子裡的咖啡液面）
//   3. 成品彈出來飛向玩家（AItemFlyout）
//        起點：Tag「DispenseOrigin」的元件；沒有的話用玩家看的那顆按鈕
//   4. Tag「HideOnDispense」的元件在成品飛走時藏起來，RespawnDelay 秒後再出現（咖啡杯：「下一杯」）
//
// 沒有這個元件時，Glow Gaze Button 會直接從按鈕位置飛出成品。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/RestaurantTypes.h"
#include "DispenseFeedbackComponent.generated.h"

class USceneComponent;
class USoundBase;

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent, DisplayName = "Dispense Feedback"))
class RESTAURANTSIM01_API UDispenseFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDispenseFeedbackComponent();

	/** 倒幾秒（0 = 不倒，直接彈出，例如冰箱） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0"))
	float PourDuration = 0.f;

	/** 「Fill」元件一開始的位置（相對原位置；倒的過程中回到原位） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense")
	FVector FillOffset = FVector(0.f, 0.f, -7.f);

	/** 「Fill」元件一開始的水平大小（相對原大小；倒的過程中長回 1）。咖啡液面從杯子中間擴散開 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0", ClampMax = "1"))
	float FillScaleStart = 1.f;

	/** 「HideOnDispense」元件藏起來多久才再出現（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0"))
	float RespawnDelay = 1.2f;

	/** 打嗝壓扁的程度（0.08 = 高度少 8%）；0 = 不晃 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0", ClampMax = "0.5"))
	float WobbleAmount = 0.08f;

	/** 打嗝多久（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0.05"))
	float WobbleDuration = 0.35f;

	/** 打嗝時整台跳起來多高（公分）；0 = 不跳 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0"))
	float HopHeight = 0.f;

	/** 打嗝時左右搖晃的角度（度）；0 = 不晃 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0"))
	float ShakeAngle = 0.f;

	/** 被看的那顆按鈕往機器裡壓多深（公分），彈出成品時再彈回來（會稍微彈過頭）；0 = 不壓 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0"))
	float PressDepth = 0.f;

	/** 成品飛出來時的大小（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense")
	float FlyoutSize = 14.f;

	/** 手把震動強度（0~1） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense", meta = (ClampMin = "0", ClampMax = "1"))
	float Rumble = 0.4f;

	/** 一開始（按鈕壓下去、打嗝）的聲音 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense|Sound")
	TObjectPtr<USoundBase> StartSound;

	/** 開始倒的聲音（咖啡機的嘶嘶聲）；PourDuration = 0 時不播 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense|Sound")
	TObjectPtr<USoundBase> PourSound;

	/** 成品彈出來的聲音 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense|Sound")
	TObjectPtr<USoundBase> PopSound;

	// ---- 測試用 ----

	/** 示範模式：不是「無」時，遊戲開始後每 DemoInterval 秒自己出貨一次（看手感用，正式關卡保持「無」） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense|Debug")
	ERestaurantItem DemoItem = ERestaurantItem::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense|Debug", meta = (ClampMin = "0.1"))
	float DemoInterval = 3.f;

	/** 示範模式的播放速度（0.1 = 慢 10 倍） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Dispense|Debug", meta = (ClampMin = "0.01", ClampMax = "1"))
	float DemoTimeDilation = 1.f;

	/** 開始出貨。Source = 觸發的按鈕（沒有「DispenseOrigin」時當起點） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Dispense")
	void Dispense(ERestaurantItem Item, APawn* Viewer, USceneComponent* Source);

	/** 正在倒／正在演 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Dispense")
	bool IsBusy() const { return Time >= 0.f; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	void Release();
	void SetTagged(const TArray<TObjectPtr<USceneComponent>>& Comps, bool bVisible);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> PourComps;
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> FillComps;
	TArray<FVector> FillBase;
	TArray<FVector> FillBaseScale;

	void ApplyFill(float Amount);
	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> HideComps;
	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Origin;

	TWeakObjectPtr<APawn> Pawn;
	TWeakObjectPtr<USceneComponent> SourceComp;
	ERestaurantItem PendingItem = ERestaurantItem::None;
	FVector RootBaseScale = FVector::OneVector;
	FVector RootBaseLocation = FVector::ZeroVector;
	FRotator RootBaseRotation = FRotator::ZeroRotator;

	/** 正在被壓的按鈕和它原本的位置 */
	TWeakObjectPtr<USceneComponent> PressedComp;
	FVector PressedBase = FVector::ZeroVector;
	void RestorePressed();
	float Time = -1.f;       // 這次出貨開始後經過的秒數；< 0 = 沒在演
	bool bReleased = false;
	bool bPourStarted = false;
	FTimerHandle DemoTimer;
};
