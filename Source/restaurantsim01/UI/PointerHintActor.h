// kuoyc：右手光線的互動提示（TEAM.md：URestaurantPointerComponent → 互動提示 UI）。
//
// - 由 URestaurantHUDSubsystem 在遊戲開始時自動生成，不用放進地圖、不用改 BP_RestaurantPawn。
// - 光線（組長的 URestaurantPointerComponent）指到可互動的東西時，在指到的點上方顯示：
//     可以互動 → ［扳機］放入蛋（文字是那個物件的 GetInteractionText）
//     不能互動但物件有說明 → 黃字說明（例如血漬「要拿打掃用具才能清」）
//     沒有文字（不能互動、也沒說明）→ 不顯示
// - 一直面向玩家，遠近看起來一樣大（以 HTC Vive 初代為準，1.6 公尺外文字約 1.3°）；位置有平滑，手抖時字不會跟著抖。
// - 前面有東西也看得到（不測深度的材質），不會擋到光線和凝視（沒有碰撞）。
// - 也會顯示凝視按鈕（冰箱、咖啡機、選單按鈕，#30）的文字：光線指著按扳機會馬上觸發。
//   按鈕不能按時（例如物品欄滿了）不顯示。
// - 暫停中只顯示暫停選單按鈕的提示（跟光線的規則一樣，其他東西暫停中不能互動）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PointerHintActor.generated.h"

class UPointerHintWidget;
class UWidgetComponent;

UCLASS(NotPlaceable, Transient)
class RESTAURANTSIM01_API ARestaurantPointerHintActor : public AActor
{
	GENERATED_BODY()

public:
	ARestaurantPointerHintActor();

	virtual void Tick(float DeltaSeconds) override;

	/** 離眼睛 ReferenceDistance 時，1 像素是幾 cm（決定字的大小）。更遠、更近時等比例縮放，看起來一樣大 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PointerHint", meta = (ClampMin = "0.01"))
	float CmPerPixelAtReference = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PointerHint", meta = (ClampMin = "10"))
	float ReferenceDistance = 160.f;

	/** 提示的底邊比指到的點高多少（像素，跟著縮放） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PointerHint", meta = (ClampMin = "0"))
	float LiftPixels = 24.f;

	/** 從指到的點往玩家拉近幾 cm，避免插進物件裡 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PointerHint", meta = (ClampMin = "0"))
	float PullTowardViewer = 8.f;

	/** 位置平滑的速度（越大越跟手） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PointerHint", meta = (ClampMin = "1"))
	float FollowSpeed = 14.f;

	/** 目前有沒有顯示提示（測試用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|PointerHint")
	bool IsHintVisible() const { return bVisible; }

private:
	void HideHint();
	UPointerHintWidget* GetHintWidget() const;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|PointerHint")
	TObjectPtr<UWidgetComponent> Panel;

	TWeakObjectPtr<UObject> LastTarget; // Actor 或元件（凝視按鈕）
	bool bVisible = false;
	bool bMaterialApplied = false;
};
