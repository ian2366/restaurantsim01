// 砸食材（neil）：遊戲世界開始時自動建立，不用放進地圖、也不用改玩家藍圖。
// 拿著蛋／飯／肉／醬、看著（或雷射指著）客人 → 客人旁邊出現「按下扳機砸下去」→ 按扳機丟出 AThrownFood。
// 站在合成台正前方時不能砸（怕做菜時誤丟）。客人沒有任何反應。

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FoodThrowSubsystem.generated.h"

class ACustomer;
class AThrownFood;
class APawn;
class UEnhancedInputComponent;

UCLASS()
class RESTAURANTSIM01_API UFoodThrowSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 現在按扳機會砸到的客人（不能砸就是 nullptr）。讀玩家的雷射和視線 */
	ACustomer* GetThrowTarget(APawn* Pawn) const;

	/** 同上，雷射指的、視線看的、頭的位置由呼叫的人給（測試用） */
	ACustomer* GetThrowTargetFrom(APawn* Pawn, UObject* PointerHovered, AActor* GazeActor, const FVector& ViewerLoc) const;

	/** 扳機：能砸就丟出去 */
	bool TryThrow(APawn* Pawn);

	/** 直接丟（不檢查瞄準、合成台；只檢查能丟的食材和冷卻）。扣 1 個食材 */
	AThrownFood* ThrowAt(APawn* Pawn, ACustomer* Target);

	float GetCooldownLeft() const { return CooldownLeft; }

	/** 頭（相機）的位置 */
	static FVector GetViewerLocation(const APawn* Pawn);

private:
	void BindTrigger(APawn* Pawn);
	void OnTriggerPressed();
	void UpdatePrompt(APawn* Pawn);

	float CooldownLeft = 0.f;
	TWeakObjectPtr<UEnhancedInputComponent> BoundInput;
	uint32 TriggerHandle = 0;
};
