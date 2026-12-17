// 客人臉上食材痕跡的圖（neil）：用程式畫，不用另外做美術資源。
// 每種食材一張 Size×Size 的圖（RGB = 顏色，A = 不透明度），給 UFoodSplatComponent 的貼花用。

#pragma once

#include "CoreMinimal.h"
#include "Interaction/FoodThrowConfig.h"

class UTexture2D;

struct RESTAURANTSIM01_API FFoodSplatTextures
{
	static constexpr int32 Size = 256;

	/** 畫一張痕跡圖到 Out（InSize×InSize，第 0 列是最上面，sRGB 顏色）。同一種食材每次畫出來都一樣 */
	static void Paint(EFoodSplatKind Kind, int32 InSize, TArray<FColor>& Out);

	/** 執行時用的貼圖：第一次要時才畫，之後同一種食材一直共用同一張 */
	static UTexture2D* Get(EFoodSplatKind Kind);

	/** 先把所有痕跡圖畫好、上傳（遊戲開始時呼叫，第一次砸中時圖才已經準備好） */
	static void Warm();
};
