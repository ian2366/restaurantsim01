// 會發光的凝視按鈕（neil 維護）。繼承 alex 的 Restaurant Gaze Button，功能完全一樣，另外加上看得到的回饋：
//   - 看著按鈕時，按鈕底下的模型依凝視進度慢慢變亮（0～1 秒），玩家不用看左上角也知道快拿到了
//   - 看滿觸發的瞬間「彈」一下（亮一下、放大一下）
//   - 視線移開就恢復原狀
//
// 用法：
//   1. Add Component → Glow Gaze Button（取代 Restaurant Gaze Button）
//   2. 按鈕外觀（Static Mesh）放在這個元件底下當子元件；材質要有 Glow 參數（例如 M_ToonBase 的材質實例）
//   3. Give Item 等設定和 Restaurant Gaze Button 一樣
//
// 冰箱、咖啡機都用這個。

#pragma once

#include "CoreMinimal.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "GlowGazeButtonComponent.generated.h"

class URestaurantGazeComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent, DisplayName = "Glow Gaze Button"))
class RESTAURANTSIM01_API UGlowGazeButtonComponent : public URestaurantGazeButtonComponent
{
	GENERATED_BODY()

public:
	UGlowGazeButtonComponent();

	/** 材質上的發光參數名稱（M_ToonBase 是 Glow） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze Feedback")
	FName GlowParameterName = TEXT("Glow");

	/** 看滿時的發光強度；看的過程中從 0 慢慢升到這個值（0.6 太淡看不出來，實測 2.5 才明顯） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze Feedback", meta = (ClampMin = "0"))
	float MaxGlow = 2.5f;

	/** 看著的時候放大多少（1 = 不放大） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze Feedback", meta = (ClampMin = "1"))
	float HoverScale = 1.05f;

	/** 觸發瞬間的發光強度（要比 MaxGlow 亮，才看得出「彈一下」） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze Feedback", meta = (ClampMin = "0"))
	float PulseGlow = 5.0f;

	/** 觸發瞬間額外放大多少（1.15 = 再大 15%） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze Feedback", meta = (ClampMin = "1"))
	float PulseScale = 1.15f;

	/** 觸發的「彈一下」持續幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze Feedback", meta = (ClampMin = "0.01"))
	float PulseDuration = 0.25f;

	/** 拿不到東西（例如物品欄滿了）時，按鈕左右抖動的距離（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze Feedback", meta = (ClampMin = "0"))
	float DenyShakeDistance = 1.2f;

	/** 拿不到東西時抖幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze Feedback", meta = (ClampMin = "0.01"))
	float DenyDuration = 0.35f;

	/**
	 * 按鈕底下的模型就是那樣食材本身（冰箱裡的食材，#61）。拿的時候：
	 *   食材往上、往玩家浮起來（Grab Lift）→ 光圈爆開＋星星 → 飛進物品欄 → 架上隔一下再「補貨」彈回來
	 * 沒勾的話照舊：交給 Dispense Feedback（咖啡機）或直接從按鈕飛出去
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food")
	bool bRefillOnTake = false;

	/** 食材浮起來要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (ClampMin = "0.01", EditCondition = "bRefillOnTake"))
	float GrabLiftDuration = 0.22f;

	/** 浮起來多高（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (EditCondition = "bRefillOnTake"))
	float GrabLiftHeight = 9.f;

	/** 同時往玩家靠近多少（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (EditCondition = "bRefillOnTake"))
	float GrabTowardViewer = 12.f;

	/** 浮起來時放大幾倍 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (ClampMin = "0.1", EditCondition = "bRefillOnTake"))
	float GrabScale = 1.35f;

	/** 飛走後隔幾秒開始補貨 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (ClampMin = "0", EditCondition = "bRefillOnTake"))
	float RefillDelay = 0.35f;

	/** 補貨彈回來要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (ClampMin = "0.05", EditCondition = "bRefillOnTake"))
	float RefillDuration = 0.4f;

	/** 擺著的時候輕輕上下浮動幾公分（0 = 不動） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (ClampMin = "0"))
	float IdleBob = 0.f;

	/** 浮動快慢（每秒幾下） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (ClampMin = "0"))
	float IdleBobSpeed = 0.8f;

	/** 看著的時候食材周圍的進度光圈（材質要有 Glow、Progress 參數，例如 M_Neil_GrabRing）；空的 = 不顯示 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food")
	TObjectPtr<UMaterialInterface> ProgressRingMaterial;

	/** 光圈直徑（公分）；0 = 依食材大小自動算 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (ClampMin = "0"))
	float RingSize = 0.f;

	/** 拿到時噴出來的星星（例如 M_Neil_Sparkle）；空的 = 不噴 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food")
	TObjectPtr<UMaterialInterface> SparkleMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food", meta = (ClampMin = "0", ClampMax = "24"))
	int32 SparkleCount = 10;

	/** 看著的時候疊在食材上的發光外框（Overlay Material，要有 Glow 參數，例如 M_Neil_FoodHighlight） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Food")
	TObjectPtr<UMaterialInterface> HighlightOverlay;

	/** 冰箱開門時讓食材「彈出來」：先藏著，Delay 秒後從 0 彈到原大小 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Food")
	void PlayPopIn(float Delay);

	/** 只演「拿起來」的動畫（不給東西；展示、截圖用） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Food")
	void PlayTakeAnimation(APawn* Viewer);

	/** 是不是正在浮起來（測試和除錯用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Food")
	bool IsGrabbing() const { return GrabTime >= 0.f; }

	/** 食材模型目前「彈出來」的比例：0 = 還沒出現／被拿走，1 = 正常（測試和除錯用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Food")
	float GetItemPop() const { return ItemPop; }

	/** 是不是正在補貨（或開門彈出來）（測試和除錯用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Food")
	bool IsRefilling() const { return RefillTime >= 0.f; }

	/** 進度光圈現在顯示的進度 0～1；沒顯示 = 0（測試和除錯用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Food")
	float GetRingProgress() const { return RingProgress; }

	/** 食材模型（按鈕底下第一個 Static Mesh） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Food")
	UStaticMeshComponent* GetItemMesh() const { return ItemMesh.Get(); }

	/** 目前的發光強度（測試和除錯用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Gaze Feedback")
	float GetCurrentGlow() const { return CurrentGlow; }

	/** 是不是正在「拿不到」的抖動中（測試和除錯用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Gaze Feedback")
	bool IsDenying() const { return DenyTimeLeft > 0.f; }

	virtual void OnGazeBegin_Implementation(APawn* Viewer) override;
	virtual void OnGazeEnd_Implementation(APawn* Viewer) override;
	virtual void OnGazeTriggered_Implementation(APawn* Viewer) override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void OnVisibilityChanged() override;

private:
	void ApplyFeedback(float Glow, float ScaleMultiplier);
	void StartGrab(APawn* Viewer);
	void FinishGrab();
	void UpdateRing(float Progress, float DeltaTime);
	void UpdateItemTransform();
	FVector GetViewerEye(const APawn* Pawn) const;

	/** 子元件上的動態材質（BeginPlay 建立） */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GlowMaterials;

	/** 正在看這個按鈕的玩家的凝視元件 */
	TWeakObjectPtr<URestaurantGazeComponent> ViewerGaze;

	FVector BaseScale = FVector::OneVector;
	float CurrentGlow = 0.f;
	float PulseTimeLeft = 0.f;
	bool bGazed = false;

	/** 「拿不到」抖動剩下的秒數，和抖動前的位置 */
	float DenyTimeLeft = 0.f;

	/** 補貨經過的秒數；-1 = 沒在補貨 */
	float RefillTime = -1.f;

	/** 浮起來經過的秒數；-1 = 沒在浮 */
	float GrabTime = -1.f;
	TWeakObjectPtr<APawn> GrabViewer;
	FVector GrabWorldOffset = FVector::ZeroVector; // 浮到最高時的位移（世界座標）
	float GrabAlpha = 0.f;                          // 0～1（含回彈）

	float BobTime = 0.f;
	float BobPhase = 0.f;
	float RingProgress = 0.f;
	float RingBurstTime = -1.f;

	TWeakObjectPtr<UStaticMeshComponent> ItemMesh;
	FTransform ItemBase;
	float ItemRadius = 8.f;  // 食材原本的大小（光圈用）
	float ItemPop = 1.f;     // 補貨／開門彈出：只縮放食材模型，按鈕（碰撞盒）不縮，避免碰撞體縮成 0

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialBillboardComponent> Ring;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMID;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HighlightMID;

	UPROPERTY(Transient)
	TObjectPtr<class UNeilBurstComponent> Sparkles;
	FVector DenyBaseLocation = FVector::ZeroVector;
};
