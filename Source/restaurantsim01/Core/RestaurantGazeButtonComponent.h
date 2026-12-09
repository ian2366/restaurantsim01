// 凝視按鈕（組長維護）。現成可用的凝視目標：加到 Actor 上、擺到按鈕的位置、調大小就好。
//
// 用法（neil：冰箱、咖啡機）：
//   1. 在藍圖 Add Component → Restaurant Gaze Button，擺在「拿取蛋」按鈕的位置，調 Box Extent
//   2. Details 設 Give Item = Egg → 玩家看 1 秒，蛋就放進物品欄（物品欄滿了不會觸發）
//      或不設 Give Item，自己綁 On Gaze Triggered 事件做別的事
//   3. 冰箱 6 種食材就加 6 個，每個設不同的 Give Item
//
// 光線＋扳機（#30）：右手光線指著按鈕按扳機（電腦測試模式按 E）會馬上觸發，跟看滿一樣
//   （給 Give Item、呼叫 On Gaze Triggered）。不想讓某顆按鈕用扳機，把 Allow Pointer 關掉。
//   暫停中只有勾了 Tick Even When Paused 的 Actor 上的按鈕能用（跟凝視一樣，給暫停選單用）。
//
// 碰撞：只擋 Visibility（視線、光線打得到），不擋人和東西，遊戲中看不到。

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Core/RestaurantGazeTarget.h"
#include "Core/RestaurantInteractable.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantGazeButtonComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRestaurantGazeButtonEvent, APawn*, Viewer);

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantGazeButtonComponent : public UBoxComponent, public IRestaurantGazeTarget, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	URestaurantGazeButtonComponent();

	/** 看滿之後放進玩家物品欄的東西；None = 不給東西，只觸發事件 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	ERestaurantItem GiveItem = ERestaurantItem::None;

	/** 提示文字；空的話自動用「拿取 <Give Item>」 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	FText GazeText;

	/** 要看幾秒；0 以下 = 用玩家的預設值（1 秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	float DwellTime = -1.f;

	/** 關掉時看不到也不會觸發（凝視和光線都不行） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	bool bGazeEnabled = true;

	/** 光線指著按扳機（電腦測試模式按 E）也能馬上觸發 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Gaze")
	bool bAllowPointer = true;

	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Gaze")
	FOnRestaurantGazeButtonEvent OnGazeBeginEvent;

	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Gaze")
	FOnRestaurantGazeButtonEvent OnGazeEndEvent;

	/** 看滿停留時間（有 Give Item 的話，東西已經放進物品欄了） */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Gaze")
	FOnRestaurantGazeButtonEvent OnGazeTriggeredEvent;

	// IRestaurantGazeTarget
	virtual bool CanGaze_Implementation(APawn* Viewer) const override;
	virtual float GetGazeDwellTime_Implementation() const override;
	virtual FText GetGazeText_Implementation(APawn* Viewer) const override;
	virtual void OnGazeBegin_Implementation(APawn* Viewer) override;
	virtual void OnGazeEnd_Implementation(APawn* Viewer) override;
	virtual void OnGazeTriggered_Implementation(APawn* Viewer) override;

	// IRestaurantInteractable：光線＋扳機
	virtual FText GetInteractionText_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* Instigator, ERestaurantItem HeldItem) override;
};
