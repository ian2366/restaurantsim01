// kuoyc：物品欄（PLAN 4.5、第 8 節：5 格，一格一樣東西，不能疊加）。
//
// - 綁玩家 Pawn 上的 URestaurantInventoryComponent（alex）：
//   OnInventoryChanged → 重畫格子（有變動的格子彈一下）；OnSelectedSlotChanged → 移動黃色選取框。
//   Pawn 晚生成或被換掉時會自動重新綁定。
// - 東西「飛進物品欄」時（neil 的 AItemFlyout，#43），那一格等它飛到才換內容、彈一下：見 ExpectItemFlyout。
// - 每格：左上角編號 1～N（對應電腦測試模式的數字鍵）、中間物品名稱、底下類別顏色條。
//   選取的格子黃框 + 放大；空格變淡。上方顯示「手上：xxx」（= 目前選的格子）。
// - 物品名稱用 ian 的 UItemNameLibrary::GetItemDisplayName（打包後也是中文）。
// - 圖示：FRestaurantUIStyle::FindItemIcon（rayyo 的 /Game/Art/Textures/Icons/T_Icon_<英文代號>），沒有就只顯示文字。
// - 版面全部用 C++ 在 WidgetTree 裡產生。由 ARestaurantHUDActor 的 WidgetComponent 顯示，
//   VR 在視線正下方、只跟著身體轉（#60），電腦測試模式在相機前方偏下。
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

	/** 畫面上顯示的物品（等飛入動畫時，可能跟物品欄實際的內容不同） */
	ERestaurantItem Item = ERestaurantItem::None;
	float PopRemaining = 0.f;

	/** 上一次換內容之前顯示的物品、換的那一幀：ExpectItemFlyout 晚一步（同一幀）才呼叫時，退回這個樣子 */
	ERestaurantItem PrevItem = ERestaurantItem::None;
	uint64 ChangedFrame = 0;

	/** 不是 None = 物品欄裡其實已經是這個東西，但它還在飛過來，畫面先維持 Item，飛到了才換、才彈一下 */
	ERestaurantItem WaitingItem = ERestaurantItem::None;
	/** 最多再等幾秒（保底：沒收到「飛到了」也會換） */
	float WaitRemaining = 0.f;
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

	/** 格子建好了、也綁到物品欄了（Widget 第一次畫之前還沒有格子，GetDisplayedItem 不能用） */
	bool IsReady() const { return SlotWidgets.Num() > 0 && BoundInventory.IsValid(); }

	UFUNCTION(BlueprintPure, Category = "Restaurant|UI")
	URestaurantInventoryComponent* GetBoundInventory() const { return BoundInventory.Get(); }

	// ---- 等「飛進物品欄」的動畫（#43）----
	// 物品欄的資料在「拿到」的那一刻就更新了，但 neil 的 AItemFlyout 要再過一陣子（冰箱約 0.8 秒、
	// 咖啡要先倒完、砧板要等最後一刀）才飛到。這段時間那一格先維持原本的樣子，飛到了才換、才彈一下。
	// 一般透過 ARestaurantHUDActor::ExpectItemFlyout / NotifyItemFlyoutLanded 呼叫。

	/**
	 * 接下來會有一個 Item 飛進物品欄。物品欄在同一幀之前已經更新、或之後才更新都可以。
	 * MaxWaitSeconds：最多等幾秒，沒收到 NotifyItemFlyoutLanded 也會照常顯示（暫停中不計時）。
	 */
	void ExpectItemFlyout(ERestaurantItem Item, float MaxWaitSeconds);

	/** Item 飛到了：等它的那一格換成新的內容並彈一下 */
	void NotifyItemFlyoutLanded(ERestaurantItem Item);

	/** 第 SlotIndex 格畫面上顯示的物品（等飛入時是舊的內容） */
	ERestaurantItem GetDisplayedItem(int32 SlotIndex) const;

	/** 第 SlotIndex 格是不是正在等東西飛過來 */
	bool IsSlotWaitingForFlyout(int32 SlotIndex) const;

	/** 第 SlotIndex 格是不是正在彈 */
	bool IsSlotPopping(int32 SlotIndex) const;

	/** 測試用：直接綁定某個物品欄（之後不會再自動改綁玩家 Pawn 的物品欄） */
	void BindInventoryForTest(URestaurantInventoryComponent* Inventory);

	/** 格子內容變動時彈一下的時間（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0.05"))
	float PopDuration = 0.25f;

	/** 彈一下最多放大多少（0.2 = 120%） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0"))
	float PopScale = 0.2f;

	/** 選取的格子放大多少 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "1"))
	float SelectedScale = 1.12f;

	/** 還沒綁到物品欄前先畫幾格 */
	static constexpr int32 DefaultSlotCount = 5;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();
	void RebuildSlots(int32 Count);
	bool TryBindInventory();
	void BindInventory(URestaurantInventoryComponent* Inventory);
	void Unbind();
	void RefreshAll(bool bPopChanged);
	void RefreshSlot(int32 SlotIndex, bool bPopIfChanged);
	/** 依照 SlotWidgets[SlotIndex].Item 畫出名稱、圖示、顏色條 */
	void ApplySlotContent(int32 SlotIndex);
	/** 不等了（飛到了或超過時間）：顯示物品欄現在的內容並彈一下 */
	void StopWaiting(int32 SlotIndex);
	void TickFlyoutWaits(float DeltaSeconds);
	void RefreshSelection();
	void RefreshHeldText();
	void ApplySlotTransform(int32 SlotIndex);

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

	/** 先說了「會飛過來」、但物品欄還沒出現這個東西的（砧板：先呼叫 Expect，呼叫的人之後才放進物品欄） */
	struct FPendingFlyout
	{
		ERestaurantItem Item = ERestaurantItem::None;
		float Remaining = 0.f;
	};
	TArray<FPendingFlyout> PendingFlyouts;

	TWeakObjectPtr<URestaurantInventoryComponent> BoundInventory;
	bool bManualBinding = false;
	int32 SelectedSlot = 0;
	bool bNeedsRedraw = true;
};
