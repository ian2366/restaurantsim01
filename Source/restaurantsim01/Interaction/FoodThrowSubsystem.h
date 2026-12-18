// 砸食材（neil，#63）：遊戲世界開始時自動建立，不用放進地圖、也不用改玩家藍圖。
// 拿著蛋／飯／肉／醬（或咖啡）、看著（或雷射指著）客人 → 客人旁邊出現「按左扳機砸下去」（咖啡是「潑下去」）
// → 按左扳機（alex 的 IA_Restaurant_Throw；還沒加之前自己讀左扳機的按鍵；桌機 F）丟出 AThrownFood。右扳機還是互動，兩個按鍵互不影響。
// 砸中：照 UFoodThrowConfig::GetHitRule——一般食材扣 HitDamage 血、剩下的耐心乘上 PatienceScale、丟一個少一個；
// 蛋無限丟、扣 1 血、不減耐心。站在合成台正前方時不能砸（怕做菜時誤丟）。

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/RestaurantTypes.h"
#include "InputCoreTypes.h"
#include "FoodThrowSubsystem.generated.h"

class ACustomer;
class AThrownFood;
class AFoodThrowPrompt;
class APawn;
class UEnhancedInputComponent;

UCLASS()
class RESTAURANTSIM01_API UFoodThrowSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** 丟東西的按鍵（alex 在 Core 加，#63） */
	static const TCHAR* ThrowActionPath;

	/** 鍵盤 F：alex 的按鍵還沒加之前用（電腦模式、戴頭盔時都可以；頭盔時是左扳機的備案） */
	static const FKey DesktopKey;

	/** 要不要自己讀 F 鍵：alex 的丟東西按鍵還沒綁上就讀（綁上之後由那個按鍵負責，免得一按丟兩個）。
	 *  戴頭盔也讀：左扳機沒有實測過，萬一沒反應，旁邊的人按鍵盤 F 一樣能砸 */
	static bool UsesDesktopKey(bool bThrowActionBound, bool bVR) { return !bThrowActionBound; }

	/** 戴頭盔、alex 的丟東西按鍵還沒綁上：自己讀左扳機（GetVRTriggerKeys） */
	static bool UsesVRTriggerKeys(bool bThrowActionBound, bool bVR) { return !bThrowActionBound && bVR; }

	/** 左扳機的按鍵（Vive、Index、Oculus）。模板的 IMC_Weapon_Left 已經把它們綁給 OpenXR */
	static const TArray<FKey>& GetVRTriggerKeys();

	/** 能不能顯示「按…砸下去」：有綁按鍵，或電腦模式可以按 F，或戴頭盔可以按左扳機 */
	static bool CanPromptThrow(bool bThrowActionBound, bool bVR)
	{
		return bThrowActionBound || UsesDesktopKey(bThrowActionBound, bVR) || UsesVRTriggerKeys(bThrowActionBound, bVR);
	}

	/** 現在按左扳機會砸到的客人（不能砸就是 nullptr）。自己往準星（雷射）方向瞄，任何位置的客人都算；瞄不到才看雷射和視線 */
	ACustomer* GetThrowTarget(APawn* Pawn) const;

	/** 同上，雷射指的、視線看的、頭的位置由呼叫的人給（測試用） */
	ACustomer* GetThrowTargetFrom(APawn* Pawn, UObject* PointerHovered, AActor* GazeActor, const FVector& ViewerLoc) const;

	/** 左扳機：能砸就丟出去 */
	bool TryThrow(APawn* Pawn);

	/** 直接丟（不檢查瞄準、合成台；只檢查能丟的食材和冷卻）。扣 1 個食材（蛋不扣），冷卻照那種食材的規則 */
	AThrownFood* ThrowAt(APawn* Pawn, ACustomer* Target);

	float GetCooldownLeft() const { return CooldownLeft; }

	/** 依現在能不能砸，顯示或藏起提示（每幀呼叫）。From 版本由呼叫的人給雷射、視線、頭的位置（測試用） */
	void UpdatePromptFrom(APawn* Pawn, UObject* PointerHovered, AActor* GazeActor, const FVector& ViewerLoc, bool bVR);

	/** 提示框（第一次需要時才生成） */
	AFoodThrowPrompt* GetPrompt();

	/** 示範用：不用玩家、不扣物品、不扣血，從客人正前方 250 cm 丟過去（DemoInterval > 0 時 Tick 會輪流呼叫） */
	AThrownFood* DemoThrow(ERestaurantItem Item, ACustomer* Target);

	/** 頭（相機）的位置 */
	static FVector GetViewerLocation(const APawn* Pawn);

	/** 往準星方向瞄到的客人：有雷射（VR 右手；電腦模式掛在相機上）就照雷射，沒有就照相機 */
	ACustomer* FindAimedCustomer(const APawn* Pawn) const;

private:
	void BindTrigger(APawn* Pawn);
	void OnTriggerPressed();
	void UpdatePrompt(APawn* Pawn);
	void TickDemo(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<AFoodThrowPrompt> Prompt;

	float CooldownLeft = 0.f;
	float DemoTimer = 0.f;
	int32 DemoIndex = 0;
	TWeakObjectPtr<UEnhancedInputComponent> BoundInput;
	uint32 TriggerHandle = 0;
	/** 還沒綁成功時（按鍵還沒加、玩家的輸入還沒建好）隔多久再試 */
	float RebindTimer = 0.f;
};
