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
	/** 只有蛋、飯、肉、醬能丟（蔥、菜有砧板／水槽互動；咖啡客人會點） */
	static bool IsThrowable(ERestaurantItem Item);

	/** 雷射指的優先，其次是視線；元件會換成它的 Actor。被打倒的客人不算 */
	static ACustomer* ResolveTarget(UObject* PointerHovered, AActor* GazeActor);

	/** 頭的位置是否在合成台正面往外 FrontDepth、左右各多 SideMargin 的範圍內（正面 = 台子的 local +X，高度不限） */
	static bool IsInFrontOf(const AAssemblyStation* Station, const FVector& ViewerLoc, float FrontDepth, float SideMargin);

	/** 世界裡任何一個合成台的正前方 */
	static bool IsBlockedByAssembly(const UWorld* World, const FVector& ViewerLoc, float FrontDepth, float SideMargin);
};
