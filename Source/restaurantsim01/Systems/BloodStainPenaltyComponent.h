// 血漬沒清扣分（ian，achen 12/9 決定，#4）：客人被打倒、生成血漬時，ACustomer 會在血漬上掛這個元件。
// 血漬放著 Delay 秒（企劃 5 分鐘）還在 → 餐廳評分 -Penalty（企劃 5 分），每灘只扣一次。
// 血漬被拖把清乾淨時 neil 的 BP_BloodStain 會 Destroy，元件跟著消失，計時就取消了，不用改 neil 的程式。
// 用 World 的計時器：遊戲暫停時不計時；關卡結束後不扣分（URestaurantLevelSubsystem 會擋）。
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BloodStainPenaltyComponent.generated.h"

UCLASS(ClassGroup = (Restaurant))
class RESTAURANTSIM01_API UBloodStainPenaltyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBloodStainPenaltyComponent();

	// 在血漬 Actor 上掛一個扣分計時器（Actor 已經 BeginPlay 也可以）。Delay 或 Penalty <= 0 就不掛，回傳 nullptr。
	static UBloodStainPenaltyComponent* AttachTo(AActor* Stain, float Delay, int32 Penalty);

	// 還剩幾秒會扣分（已經扣過或沒在計時回傳 0）。UI 想顯示「血漬快臭了」可以用。
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain")
	float GetRemainingTime() const;

	// 已經扣過分了
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain")
	bool HasPenalized() const { return bPenalized; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Start(float Delay, int32 InPenalty);
	void OnPenaltyTimer();

	FTimerHandle PenaltyTimer;
	int32 Penalty = 0;
	bool bPenalized = false;
};
