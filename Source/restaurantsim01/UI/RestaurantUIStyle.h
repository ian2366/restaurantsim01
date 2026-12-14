// kuoyc：UI 共用的字型、顏色和小工具。不是 UCLASS，所有 UI Widget 直接呼叫。
//
// 字型：
//   - 用 /Game/UI/Fonts/ 的 Noto Sans TC（OFL 授權）：粗體 FF_NotoSansTC_Bold_Font、一般 FF_NotoSansTC_Regular_Font。
//     兩個是分開的 Font 資源（UE 的 Python 不能把兩個字重合併成一個 Font），GetFont 依 bBold 選。
//   - 找不到時用引擎預設字型（Roboto + 引擎內建的中文 fallback），打包後中文可能變方塊。
//
// 物品的中文名稱不放這裡：一律用 ian 的 UItemNameLibrary::GetItemDisplayName（打包後也是中文）。

#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "Core/RestaurantTypes.h"

class UTextBlock;
class UTexture2D;
class UMaterialInterface;
class UWidgetComponent;
class AActor;
class UObject;

/** kuoyc 的 UI 共用 Log 分類。Output Log 篩選「LogRestaurantUI」 */
RESTAURANTSIM01_API DECLARE_LOG_CATEGORY_EXTERN(LogRestaurantUI, Log, All);

struct RESTAURANTSIM01_API FRestaurantUIStyle
{
	/** 專案中文字型資源的路徑（物件路徑）：粗體、一般 */
	static const TCHAR* ProjectFontPath;
	static const TCHAR* ProjectFontRegularPath;

	/** 取得 UI 字型。bBold = 粗體（只有其中一個字重的資源時兩種都用它） */
	static FSlateFontInfo GetFont(int32 Size, bool bBold = true);

	/** 目前是否用到專案字型（false = 引擎預設字型） */
	static bool IsUsingProjectFont();

	/** 圓角色塊。OutlineWidth > 0 時加外框 */
	static FSlateBrush MakeRoundedBrush(const FLinearColor& Color, float Radius,
		const FLinearColor& OutlineColor = FLinearColor::Transparent, float OutlineWidth = 0.f);

	/** 套用 UI 字型、白字、陰影 */
	static void StyleText(UTextBlock* Text, int32 FontSize, bool bBold = true);

	// ---- 顏色 ----
	static const FLinearColor PanelBackground; // 深色底（不能太透明：白牆前面字會看不清楚）
	static const FLinearColor TextPrimary;     // 白字
	static const FLinearColor TextDim;         // 灰字（次要資訊）
	static const FLinearColor BarBackground;   // 進度條底色
	static const FLinearColor SlotBackground;  // 物品欄格子底色
	static const FLinearColor Highlight;       // 選取框（黃）
	static const FLinearColor Good;            // 綠
	static const FLinearColor Warning;         // 黃
	static const FLinearColor Danger;          // 紅

	// ---- 物品類別顏色（物品欄格子底下的色條） ----
	static const FLinearColor ItemIngredient;  // 食材（冰箱拿的）
	static const FLinearColor ItemPrepared;    // 處理過的食材（蔥末、洗過的菜）
	static const FLinearColor ItemDrink;       // 飲料（咖啡）
	static const FLinearColor ItemDish;        // 料理
	static const FLinearColor ItemOther;       // 碗、打掃用具

	/** 物品所屬類別的顏色。None 回傳透明 */
	static FLinearColor GetItemCategoryColor(ERestaurantItem Item);

	/**
	 * 物品圖示。依序找：
	 *   1. /Game/UI/Icons/T_Item_<英文代號>：UI 專用的覆蓋圖（想換某一張圖示時放這裡）
	 *   2. /Game/Art/Textures/Icons/T_Icon_<英文代號>：rayyo 的物品圖示（只讀取，不修改）
	 * 英文代號用 ian 的 UItemNameLibrary::GetItemCodeName（例如 EggFriedRice）。
	 * 找不到回傳 nullptr（只顯示文字）。每個物品只找一次，結果會快取。
	 */
	static UTexture2D* FindItemIcon(ERestaurantItem Item);

	// ---- 3D Widget（WidgetComponent）共用設定 ----

	/**
	 * VR 用的 World Space WidgetComponent 設定：透明、單面、Pivot 置中、沒有碰撞（凝視射線、右手光線、桌面準心都會穿過去）、
	 * 不投影、手動重繪（要畫時呼叫 RequestRedraw()）、暫停中也能重繪。
	 */
	static void SetupWorldWidget(UWidgetComponent* Widget);

	/** 不做深度測試的 Widget 材質路徑（從引擎的 Widget3DPassThrough 複製，勾了 Disable Depth Test） */
	static const TCHAR* NoDepthWidgetMaterialPath;

	/** 不做深度測試的 Widget 材質：永遠畫在場景最上面，不會被桌子、牆擋住。找不到回傳 nullptr（用引擎預設材質） */
	static UMaterialInterface* GetNoDepthWidgetMaterial();

	// ---- 浮在玩家面前的選單（暫停選單、結算畫面）共用的擺放方式 ----

	struct FFloatingMenuPlacement
	{
		FTransform ActorTransform; // 選單 Actor 的位置和旋轉（+X 朝向玩家）
		float Scale = 0.1f;        // Widget 的縮放（cm / 像素）
		float Distance = 0.f;      // 離眼睛幾 cm
		bool bMovedCloser = false; // 前方有牆，放近了
	};

	/**
	 * 選單擺在玩家眼睛高度的正前方（只看水平方向，低頭打開也不會跑到地上），之後固定在世界中（VR 比較不暈）。
	 * 前方有牆時放近（最近 MinDistance）並等比例縮小，看起來一樣大，按鈕才不會被牆擋住。
	 * GazePixelY：打開時視線要落在 Widget 的哪一列（像素），通常是標題、資訊列，不要是按鈕，避免一打開就誤選。
	 * 找不到玩家相機時回傳 false。
	 */
	static bool ComputeFloatingMenuPlacement(const UObject* WorldContext, const AActor* IgnoreActor, const FVector2D& DesignSize,
		float WorldWidth, float Distance, float MinDistance, float GazePixelY, FFloatingMenuPlacement& Out);

	// ---- 掛在左手旁邊的面板（物品欄、配方卡，#59）共用的擺放方式 ----

	/**
	 * 面板中心放在「從眼睛看過去」手的右邊 RightCm、上方 UpCm，正面（+X）朝向眼睛、字不會歪。
	 * 只用眼睛和手的位置算，不用手把自己的座標軸：Vive／Cosmos／Focus 3 的 Grip 軸向不一樣，
	 * 照手把的軸放的話「上方」在實機會變成下面。
	 * CameraRight：相機的右方向（世界座標）。歪頭不影響（只取水平方向）。
	 */
	static FTransform ComputeHandPanelTransform(const FVector& Eye, const FVector& CameraRight, const FVector& Hand, float RightCm, float UpCm);
};
