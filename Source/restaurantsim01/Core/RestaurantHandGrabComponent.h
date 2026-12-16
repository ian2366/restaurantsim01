// 用手直接抓、直接按（組長維護，#31 ian 的提案）。光線＋扳機、凝視照舊，這是多一種方式：手碰得到就用手。
//
// - 抓：右手空著（物品欄選到空格），伸到東西旁邊按握把 → 等於空手按扳機（放置格、組裝區、拖把架…）
//       冰箱裡的食材手上有東西也能抓，會放進空格並自動選到那一格
// - 放：手上有東西，握著握把伸到上菜點／放置格／組裝區／砧板… → 鬆開握把 = 拿著東西按扳機
//       附近沒有能放的地方：東西留在手上（不會掉到地上）
// - 按：手（左右都可以）碰到凝視按鈕（咖啡機…）就觸發，離開後才能再按
//
// 目標就是實作 IRestaurantInteractable、光線打得到（擋 Visibility）的東西，所以各區塊的藍圖和程式都不用改。
// 防誤觸：
// - 抓起來之後手沒離開就鬆開：不會又放回去
// - 這次握著的時候有打到人、或手還在揮：鬆開不會放東西（不然握拳打客人會把食材塞給他，扣 25 分）
// - 不直接塞給客人（Pawn），只能放到他桌上的上菜點；想直接給人用光線
// - 冰箱裡的食材（Refill On Take）碰到不會拿，要按握把，不然手伸進去會一路亂拿
//
// 按鍵：蘑菇頭手把 = 右握把（IA_Restaurant_Grab）。初代 Vive 的右握把還要換物品欄：手邊有東西時是抓／放，沒有時照舊換格。
// URestaurantPlayerInputComponent 會自動加這個元件，只有 VR 時有作用。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantHandGrabComponent.generated.h"

class URestaurantInventoryComponent;
class USceneComponent;

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantHandGrabComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URestaurantHandGrabComponent();

	/** 左右手的元件名稱（BP_RestaurantPawn） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Hand")
	FName RightHandComponentName = TEXT("MotionControllerRightGrip");

	UPROPERTY(EditAnywhere, Category = "Restaurant|Hand")
	FName LeftHandComponentName = TEXT("MotionControllerLeftGrip");

	/** 離手多近抓得到、放得到（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Hand", meta = (ClampMin = "1"))
	float GrabRadius = 12.f;

	/** 抓起來之後手要離開多遠，才能放回同一個地方（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Hand", meta = (ClampMin = "0"))
	float LeaveDistance = 25.f;

	/** 手碰到按鈕就觸發 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Hand")
	bool bEnableTouch = true;

	/** 離手多近算碰到按鈕（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Hand", meta = (ClampMin = "1"))
	float TouchRadius = 7.f;

	/** 碰一次之後幾秒內不會再觸發（兩隻手一起算） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Hand", meta = (ClampMin = "0"))
	float TouchCooldown = 0.5f;

	/** 按下握把（按鍵會呼叫）。VR 沒開、或手邊沒有能抓／放的東西時回傳 false */
	bool PressGrip();

	/** 鬆開握把（按鍵會呼叫） */
	void ReleaseGrip();

	/** 握著握把 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Hand")
	bool IsGripping() const { return bGripping; }

	/** 手在 Hand 這裡時，按握把會抓到誰（bPlace = 鬆開握把會放到誰那裡）；沒有回傳 None。只查，不會真的抓。檢查場景擺設用 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Hand")
	UObject* GetTargetAt(FVector Hand, bool bPlace) const;

	// ---- 以下直接給手的位置，按鍵和 Tick 會呼叫；測試也用這些 ----

	/** 在 Hand 按下握把。手邊有能抓或能放的東西回傳 true */
	bool PressGripAt(const FVector& Hand);

	/** 在 Hand 鬆開握把。有放下東西回傳 true */
	bool ReleaseGripAt(const FVector& Hand);

	/** 握著時手移動了：離開抓起來的地方之後才能放回去 */
	void UpdateGripAt(const FVector& Hand);

	/** 某隻手（0 = 右、1 = 左）現在的位置：新碰到按鈕就觸發。有觸發回傳 true */
	bool UpdateTouchAt(int32 HandIndex, const FVector& Hand);

	/** 這次握著不要放東西（打到人時自動呼叫） */
	void CancelPlace();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EHandAction : uint8
	{
		Take,  // 按下握把
		Place, // 鬆開握把
		Touch  // 碰到按鈕
	};

	UFUNCTION()
	void HandlePunch(AActor* HitActor, float HandSpeed);

	/** 離手最近、這個動作可以用的東西 */
	UObject* FindTarget(const FVector& Hand, float Radius, EHandAction Action) const;
	bool IsTargetUsable(UObject* Target, EHandAction Action) const;

	/** 手的元件；沒在追蹤時回傳 nullptr（位置不準，不能用） */
	const USceneComponent* FindTrackedHand(FName ComponentName) const;
	bool IsHandSwinging() const;
	URestaurantInventoryComponent* GetInventory() const;

	bool bGripping = false;
	bool bPlaceCancelled = false;

	/** 這次握著時抓的東西和抓的位置；手離開後清掉 */
	TWeakObjectPtr<UObject> GrabSource;
	FVector GrabLocation = FVector::ZeroVector;

	/** 每隻手正碰著的按鈕（離開才清掉） */
	TWeakObjectPtr<UObject> Touching[2];
	double LastTouchTime = -100.0;
};
