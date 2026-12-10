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

private:
	void ApplyFeedback(float Glow, float ScaleMultiplier);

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
	FVector DenyBaseLocation = FVector::ZeroVector;
};
