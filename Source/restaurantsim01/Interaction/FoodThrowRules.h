// 砸食材的規則（純函式，neil）：能不能丟、瞄的是哪個客人、是不是站在合成台正前方。

#pragma once

#include "CoreMinimal.h"
#include "Core/RestaurantTypes.h"

class AActor;
class AAssemblyStation;
class ACustomer;
class UWorld;

struct RESTAURANTSIM01_API FFoodThrowRules
{
	/** 蛋、飯、肉、醬用丟的，咖啡用潑的（蔥、菜有砧板／水槽互動，不能丟） */
	static bool IsThrowable(ERestaurantItem Item);

	/** 雷射指的優先，其次是視線；元件會換成它的 Actor。被打倒的客人不算 */
	static ACustomer* ResolveTarget(UObject* PointerHovered, AActor* GazeActor);

	/** 從 Start 往 Direction 瞄：先用線、再用半徑 Radius 的球掃，打到活著的客人就是他（不管在走路、排隊還是坐著）。
	 *  中間先擋到別的東西就不算。Ignore（玩家自己）和它身上掛的東西不會擋 */
	static ACustomer* FindAimedCustomer(const UWorld* World, const FVector& Start, const FVector& Direction, float Range, float Radius, const AActor* Ignore);

	/** 頭的位置是否在合成台正面往外 FrontDepth、左右各多 SideMargin 的範圍內（正面 = 台子的 local +X，高度不限） */
	static bool IsInFrontOf(const AAssemblyStation* Station, const FVector& ViewerLoc, float FrontDepth, float SideMargin);

	/** 世界裡任何一個合成台的正前方 */
	static bool IsBlockedByAssembly(const UWorld* World, const FVector& ViewerLoc, float FrontDepth, float SideMargin);

	/** 客人剩下的耐心乘上 Factor。呼叫 ian 的 UFUNCTION ACustomer::ScalePatience(float)（#63）；
	 *  還沒有這個函式、或參數不是一個 float／double 就什麼都不做，回傳 false */
	static bool ScalePatience(ACustomer* Customer, float Factor);
};
