// 前處理站（neil 維護）：砧板切蔥、水槽洗菜／洗碗共用這個類別，差別只在 Kind。
//
// 玩家怎麼用（接 alex 的互動系統，光線指著按扳機／電腦模式按 E）：
//   - 砧板（Kind = Chop）：物品欄選中「蔥」，按 ActionsRequired 次（預設 3 刀）→ 那格變成「蔥末」
//   - 水槽（Kind = Wash）：選中「菜」→「洗過的菜」；選中「髒碗」→「乾淨的碗」
//   - 中途換成別的東西，進度從頭算
//   結果照 alex 的 URestaurantRecipeLibrary::GetChoppedResult／GetWashedResult，規則改那邊就好。
//
// 藍圖外觀怎麼接（不用寫藍圖節點，元件加 Tag 就好）：
//   - Tag「ActionAnim」：每按一次就動一下（位移 ActionAnimOffset、旋轉 ActionAnimRotation），例如菜刀、水龍頭把手
//   - Tag「DuringAction」：只有動作進行的那一下才看得到，例如水柱
//   - Tag「While_<物品>」：正在處理那個物品時才看得到，例如「While_Scallion」放一根蔥在砧板上

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "FoodProcessorStation.generated.h"

UENUM(BlueprintType)
enum class EFoodProcessKind : uint8
{
	Chop UMETA(DisplayName = "切（砧板）"),
	Wash UMETA(DisplayName = "洗（水槽）"),
};

UCLASS(Blueprintable)
class RESTAURANTSIM01_API AFoodProcessorStation : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	AFoodProcessorStation();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Station")
	TObjectPtr<USceneComponent> Root;

	/** 砧板還是水槽 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station")
	EFoodProcessKind Kind = EFoodProcessKind::Chop;

	/** 要按幾下才處理好（砧板 3 刀、水槽 1 下） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station", meta = (ClampMin = "1"))
	int32 ActionsRequired = 3;

	/** 「ActionAnim」元件每按一下動多久（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0.01"))
	float ActionAnimDuration = 0.25f;

	/** 「ActionAnim」元件動作最大的那一刻的位移（相對原位置） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	FVector ActionAnimOffset = FVector(0.f, 0.f, -8.f);

	/** 「ActionAnim」元件動作最大的那一刻的旋轉（相對原角度） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	FRotator ActionAnimRotation = FRotator::ZeroRotator;

	/** 這個站能把 Item 處理成什麼；不能處理回傳 None */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Station")
	ERestaurantItem GetResultFor(ERestaurantItem Item) const;

	/** 正在處理的物品（沒有是 None） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Station")
	ERestaurantItem GetInProgressItem() const { return InProgressItem; }

	/** 已經按了幾下 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Station")
	int32 GetProgress() const { return Progress; }

	/** 每按一下（還沒處理好）時呼叫，藍圖可以加音效 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|Station")
	void OnActionPerformed(ERestaurantItem Item, int32 NewProgress, int32 Required);

	/** 處理好的那一下呼叫，藍圖可以加音效、特效 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|Station")
	void OnProcessed(ERestaurantItem Input, ERestaurantItem Output);

	// ---- IRestaurantInteractable（alex 的互動介面）----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void PlayActionAnim();
	void ApplyAnim(float Alpha);
	void RefreshWhileVisibility();

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> AnimComponents;
	TArray<FTransform> AnimBaseTransforms;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> DuringActionComponents;

	ERestaurantItem InProgressItem = ERestaurantItem::None;
	int32 Progress = 0;
	float AnimTimeLeft = 0.f;
};
