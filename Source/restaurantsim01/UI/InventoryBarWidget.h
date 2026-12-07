// kuoyc：物品欄（PLAN 4.5、第 8 節：5 格，一格一樣東西，不能疊加）。
//
// - 綁玩家 Pawn 上的 URestaurantInventoryComponent（alex）：
//   OnInventoryChanged → 重畫格子（有變動的格子彈一下）；OnSelectedSlotChanged → 移動黃色選取框。
//   Pawn 晚生成或被換掉時會自動重新綁定。
// - 每格：左上角編號 1～N（對應電腦測試模式的數字鍵）、中間物品名稱、底下類別顏色條。
//   選取的格子黃框 + 放大；空格變淡。上方顯示「手上：xxx」（= 目前選的格子）。
// - 物品名稱用 ian 的 UItemNameLibrary::GetItemDisplayName（打包後也是中文）。
// - 圖示：/Game/UI/Icons/T_Item_<英文代號>（例如 T_Item_EggFriedRice）存在時自動顯示，沒有就只顯示文字。
// - 版面全部用 C++ 在 WidgetTree 裡產生。由 ARestaurantHUDActor 的 WidgetComponent 顯示，
//   VR 掛在左手腕上方、電腦測試模式在相機前方偏下。
// - 效能：手動重繪。ARestaurantHUDActor 每幀呼叫 TickHUD()，只有資料變動或動畫播放中才回傳 true。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/RestaurantTypes.h"
#include "InventoryBarWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UTexture2D;
class URestaurantInventoryComponent;

/** 一格用到的元件 */
USTRUCT()
struct FInventorySlotWidgets
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Number;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Icon;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Strip;

	ERestaurantItem Item = ERestaurantItem::None;
	float PopRemaining = 0.f;
};

UCLASS()
class RESTAURANTSIM01_API UInventoryBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * 由 ARestaurantHUDActor 每幀呼叫（暫停中也會呼叫）：綁定物品欄、播放彈跳動畫。
	 * 回傳 true = 畫面有變，需要重繪 WidgetComponent。
	 */
	bool TickHUD(float DeltaSeconds);

	/** 目前格數需要的 Widget 尺寸（像素）。ARestaurantHUDActor 用它設定 Draw Size */
	FVector2D GetDesignSize() const { return ComputeDesignSize(GetSlotCount()); }
	static FVector2D ComputeDesignSize(int32 SlotCount);

	/** 第 SlotIndex 格（從 0 開始）的中心，在 Widget 裡的像素座標 */
	FVector2D GetSlotCenter(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Restaurant|UI")
	int32 GetSlotCount() const { return SlotWidgets.Num() > 0 ? SlotWidgets.Num() : DefaultSlotCount; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|UI")
	URestaurantInventoryComponent* GetBoundInventory() const { return BoundInventory.Get(); }

	/** 格子內容變動時彈一下的時間（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0.05"))
	float PopDuration = 0.25f;

	/** 彈一下最多放大多少（0.2 = 120%） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0"))
	float PopScale = 0.2f;

	/** 選取的格子放大多少 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "1"))
	float SelectedScale = 1.12f;

	/** 物品圖示的資料夾。檔名是 T_Item_<英文代號> */
	static const TCHAR* IconFolder;

	/** 還沒綁到物品欄前先畫幾格 */
	static constexpr int32 DefaultSlotCount = 5;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();
	void RebuildSlots(int32 Count);
	bool TryBindInventory();
	void Unbind();
	void RefreshAll(bool bPopChanged);
	void RefreshSlot(int32 SlotIndex, bool bPopIfChanged);
	void RefreshSelection();
	void RefreshHeldText();
	void ApplySlotTransform(int32 SlotIndex);
	UTexture2D* FindIcon(ERestaurantItem Item);

	UFUNCTION()
	void HandleInventoryChanged();

	UFUNCTION()
	void HandleSelectedSlotChanged(int32 SelectedSlot);

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Background;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> HeldPill;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeldText;

	UPROPERTY(Transient)
	TArray<FInventorySlotWidgets> SlotWidgets;

	/** 找過的圖示（找不到的不會放進來，記在 MissingIcons） */
	UPROPERTY(Transient)
	TMap<ERestaurantItem, TObjectPtr<UTexture2D>> IconCache;
	TSet<ERestaurantItem> MissingIcons;

	TWeakObjectPtr<URestaurantInventoryComponent> BoundInventory;
	int32 SelectedSlot = 0;
	bool bNeedsRedraw = true;
};
