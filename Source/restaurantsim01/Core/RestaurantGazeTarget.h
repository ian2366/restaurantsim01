// 凝視目標介面（組長維護）。docs/PLAN.md 6.2：用頭部朝向鎖定物件，停留約 1 秒觸發。
//
// 誰會用：
//   - neil：冰箱每種食材的拿取鍵、咖啡機的取得鍵 → 直接用 URestaurantGazeButtonComponent 就好，不用實作這個介面
//   - ian：客人（凝視展開完整點單）→ ACustomer 實作這個介面，OnGazeTriggered 展開、OnGazeEnd 收起
//   - kuoyc：開始選單、結算畫面的按鈕
//
// Actor 或元件（UActorComponent）都可以實作。玩家看到的東西會依序找：
//   打到的元件 → 打到的 Actor → 它的 Attach Parent，第一個有實作的就是目標。
// 碰撞：要擋 Visibility 通道，玩家的視線才打得到。

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "RestaurantGazeTarget.generated.h"

class APawn;

UINTERFACE(MinimalAPI, Blueprintable)
class URestaurantGazeTarget : public UInterface
{
	GENERATED_BODY()
};

class RESTAURANTSIM01_API IRestaurantGazeTarget
{
	GENERATED_BODY()

public:
	/** 現在能不能被凝視（例如：客人還沒點餐、冰箱關著）。預設 true */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Gaze")
	bool CanGaze(APawn* Viewer) const;

	/** 要看幾秒才觸發；回傳 0 以下就用玩家身上 URestaurantGazeComponent 的預設值（1 秒） */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Gaze")
	float GetGazeDwellTime() const;

	/** 提示文字，例如「拿取 蛋」（UI 可以顯示） */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Gaze")
	FText GetGazeText(APawn* Viewer) const;

	/** 開始看（可以做 Hover 效果） */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Gaze")
	void OnGazeBegin(APawn* Viewer);

	/** 不看了（視線移開、或觸發後移開） */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Gaze")
	void OnGazeEnd(APawn* Viewer);

	/** 看滿停留時間：觸發一次。要再觸發一次，玩家得先把視線移開再看回來 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Gaze")
	void OnGazeTriggered(APawn* Viewer);

	// 預設實作：可以看、用預設停留時間、沒有文字、事件什麼都不做。C++ 類別 override 這些 _Implementation。
	virtual bool CanGaze_Implementation(APawn* Viewer) const;
	virtual float GetGazeDwellTime_Implementation() const;
	virtual FText GetGazeText_Implementation(APawn* Viewer) const;
	virtual void OnGazeBegin_Implementation(APawn* Viewer);
	virtual void OnGazeEnd_Implementation(APawn* Viewer);
	virtual void OnGazeTriggered_Implementation(APawn* Viewer);
};
