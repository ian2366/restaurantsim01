// kuoyc：UI 共用的字型和顏色。不是 UCLASS，所有 UI Widget 直接呼叫。
//
// 字型：
//   - 專案裡有 /Game/UI/Fonts/F_RestaurantUI（Font 資源，例如 Noto Sans TC 匯入後建立）就用它。
//   - 沒有的話用引擎預設字型（Roboto + 引擎內建的中文 fallback）。編輯器、桌面模式都正常；
//     PICO（Android）打包後中文可能變方塊，所以正式打包前要放上面的字型資源。詳見 docs/progress/kuoyc.md。

#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

/** kuoyc 的 UI 共用 Log 分類。Output Log 篩選「LogRestaurantUI」 */
RESTAURANTSIM01_API DECLARE_LOG_CATEGORY_EXTERN(LogRestaurantUI, Log, All);

struct RESTAURANTSIM01_API FRestaurantUIStyle
{
	/** 專案中文字型資源的路徑（物件路徑） */
	static const TCHAR* ProjectFontPath;

	/** 取得 UI 字型。bBold = 粗體（專案字型沒有粗體 Typeface 時會用預設 Typeface） */
	static FSlateFontInfo GetFont(int32 Size, bool bBold = true);

	/** 目前是否用到專案字型（false = 引擎預設字型） */
	static bool IsUsingProjectFont();

	// ---- 顏色 ----
	static const FLinearColor PanelBackground; // 半透明深色底
	static const FLinearColor TextPrimary;     // 白字
	static const FLinearColor BarBackground;   // 進度條底色
	static const FLinearColor Good;            // 綠
	static const FLinearColor Warning;         // 黃
	static const FLinearColor Danger;          // 紅
};
