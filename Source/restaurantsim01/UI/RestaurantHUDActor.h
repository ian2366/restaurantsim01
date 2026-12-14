// kuoyc：VR 用的 3D HUD。由 URestaurantHUDSubsystem 在遊戲開始時自動生成，不用放進地圖。
//
// - 評分條：掛在玩家相機上（跟著視線移動），前方 1.5 公尺偏左上。
// - 物品欄：
//     VR（有頭盔）→ 在左手（BP_RestaurantPawn 的 MotionControllerLeftGrip）的右邊、永遠面向玩家（#59）。
//       「右邊」從玩家的眼睛看，不用手把自己的座標軸，換手把也不會跑掉。配方卡在左手上方，不會重疊。
//     電腦測試模式 → 相機前方偏下，距離 1.5 公尺以上。
//   只讀取 Pawn 的元件來掛上去，不修改 Pawn。Pawn 晚生成、被換掉都會自動重新掛。
// - 凝視進度圈（#10）：畫面正中央，放在正在看的東西的距離（0.5～5 公尺），畫面上的大小固定。
//   資料讀 alex 的 URestaurantGazeComponent；開始後把它的暫用準心（bShowReticle）關掉。
// - 所有 WidgetComponent 都是 World Space、沒有碰撞：凝視射線、右手光線、桌面準心都會直接穿過。
// - 材質用 /Game/UI/Materials/M_HUDWidget_NoDepth（不做深度測試）：HUD 永遠畫在最上面，不會被桌子、牆擋住。
// - 效能：WidgetComponent 都是手動重繪，只在資料變動或動畫播放中才重畫。
// - 暫停中照常更新（Tick Even When Paused），動畫不會卡住，手腕上的物品欄也會跟著手。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantHUDActor.generated.h"

class APawn;
class UCameraComponent;
class UGazeRingWidget;
class UInventoryBarWidget;
class URestaurantGazeComponent;
class URatingBarWidget;
class UWidgetComponent;

UCLASS(NotPlaceable, Transient)
class RESTAURANTSIM01_API ARestaurantHUDActor : public AActor
{
	GENERATED_BODY()

public:
	ARestaurantHUDActor();

	virtual void Tick(float DeltaSeconds) override;

	// ---- 評分條 ----

	/** 評分條相對於相機的位置（cm）：X 前方、Y 右方、Z 上方。距離至少 1.5 公尺 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD")
	FVector RatingPanelOffset = FVector(150.f, -56.f, 38.f);

	/** 評分條在世界中的寬度（cm）。48 cm：HTC Vive 上標題約 1.1°、分數約 1.6°，看得清楚 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD", meta = (ClampMin = "1"))
	float RatingPanelWorldWidth = 48.f;

	// ---- 物品欄 ----

	/** VR：物品欄中心在左手右邊幾 cm（從眼睛看過去的右邊）。寬 26 cm，所以左緣離手約 6 cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD")
	float InventoryHandRight = 19.f;

	/** VR：物品欄中心在左手上方幾 cm（負的 = 下面） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD")
	float InventoryHandUp = 0.f;

	/** VR：物品欄在世界中的寬度（cm）。26 cm：抬起手腕（約 50 cm 外）時物品名稱約 1.1°，HTC Vive 看得清楚 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD", meta = (ClampMin = "1"))
	float InventoryWristWorldWidth = 26.f;

	/** 電腦測試模式：物品欄相對於相機的位置（cm）。距離至少 1.5 公尺 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD")
	FVector InventoryDesktopOffset = FVector(150.f, 0.f, -55.f);

	/** 電腦測試模式：物品欄在世界中的寬度（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD", meta = (ClampMin = "1"))
	float InventoryDesktopWorldWidth = 64.f;

	// ---- 凝視進度圈 ----

	/** 從 1.5 公尺外看，進度圈的直徑（cm）。距離改變時會等比例縮放，所以畫面上看起來一樣大 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD", meta = (ClampMin = "0.5"))
	float GazeRingDiameter = 12.f;

	/** 進度圈離眼睛的距離範圍（cm）：放在正在看的東西上，但不會比 Min 近、比 Max 遠 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD", meta = (ClampMin = "10"))
	float GazeRingMinDistance = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD", meta = (ClampMin = "10"))
	float GazeRingMaxDistance = 500.f;

	/** 沒看到任何東西時，進度圈放多遠（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD", meta = (ClampMin = "10"))
	float GazeRingDefaultDistance = 150.f;

	/** 開始後把 alex 的暫用準心（URestaurantGazeComponent::bShowReticle）關掉，改用這裡的進度圈 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD")
	bool bHideCoreReticle = true;

	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	UWidgetComponent* GetGazePanel() const { return GazePanel; }

	/**
	 * 物品欄第 SlotIndex 格（從 0 開始）中心的世界座標。例如 neil 做「食材飛進物品欄」的動畫時，飛到這個位置。
	 * 物品欄還沒準備好時回傳 HUD 的位置。
	 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	FVector GetInventorySlotWorldLocation(int32 SlotIndex) const;

	/**
	 * 「東西飛進物品欄」的動畫用（#43，例如 neil 的 AItemFlyout）。
	 * 物品欄的資料在拿到的那一刻就更新了，但動畫要過一陣子才飛到；呼叫這個之後，那一格會先維持原本的樣子，
	 * 等 NotifyItemFlyoutLanded 才換成新的東西並彈一下。
	 * 在「給東西」的那一刻呼叫：物品欄在同一幀之前已經更新（AddItem 之後）、或之後才更新（Interact 回傳後）都可以。
	 * MaxWaitSeconds：保底，超過這個時間沒收到 NotifyItemFlyoutLanded 也會照常顯示（暫停中不計時）。
	 * 沒有 HUD（測試世界、別的 GameMode）時什麼都不做；物品沒有模型（不會有飛入動畫，#54）時不等，直接顯示。
	 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|HUD", meta = (WorldContext = "WorldContextObject"))
	static void ExpectItemFlyout(const UObject* WorldContextObject, ERestaurantItem Item, float MaxWaitSeconds = 4.f);

	/** 飛入動畫結束（飛到那一格、或動畫被提早刪掉）時呼叫：等 Item 的那一格換成新的東西並彈一下 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|HUD", meta = (WorldContext = "WorldContextObject"))
	static void NotifyItemFlyoutLanded(const UObject* WorldContextObject, ERestaurantItem Item);

	/**
	 * 物品欄第 SlotIndex 格（從 0 開始）「畫面上」顯示的物品：東西還在飛進來時是舊的內容（#31，給右手拿的模型用）。
	 * 回傳 false = 沒有 HUD、物品欄還沒準備好或沒有這一格，請直接用 URestaurantInventoryComponent 的內容。
	 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD", meta = (WorldContext = "WorldContextObject"))
	static bool GetDisplayedItemAt(const UObject* WorldContextObject, int32 SlotIndex, ERestaurantItem& OutItem);

	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnDisplayedItemChanged, int32 /*SlotIndex*/, ERestaurantItem /*Item*/);

	/**
	 * 某一格「畫面上」的內容變了（飛入動畫到了、或沒有動畫直接換）。每幀最多檢查一次，
	 * 所以冰箱「先放進物品欄、同一幀才說會飛過來」的情況不會先通知一次。
	 */
	FOnDisplayedItemChanged OnDisplayedItemChanged;

	/** VR 時左手的元件（物品欄、配方卡放在它旁邊）；電腦測試模式或找不到左手時是 nullptr */
	USceneComponent* FindPanelHand() const;

	/** 物品欄現在是不是在左手旁邊（false = 電腦測試模式，在相機前方） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	bool IsInventoryOnWrist() const { return bInventoryOnWrist; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	UWidgetComponent* GetRatingPanel() const { return RatingPanel; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	UWidgetComponent* GetInventoryPanel() const { return InventoryPanel; }

	/** 目前掛著的相機（還沒找到時是 nullptr） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	UCameraComponent* GetAttachedCamera() const { return AttachedCamera.Get(); }

	// ---- 測試用（只在編輯器 / Development 版作用，Shipping 版沒有效果） ----
	// 不用 console 也能測：PIE 時在 Outliner 選 RestaurantHUDActor_0，在 Details 的 Restaurant → Debug 操作。
	// 「Debug ...」的勾選框當按鈕用：勾一下，下一個 Tick 執行，然後自動取消勾選。
	// （不用 CallInEditor 按鈕：分類是 Restaurant|Debug 時，引擎會把按鈕放到別的地方，很難找）

	/** 填入非 0 的數字（例如 5 或 -25），下一個 Tick 會呼叫 ARestaurantGameMode::AddRating，然後自動歸零 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug")
	int32 DebugRatingDelta = 0;

	/** 選一個物品，下一個 Tick 會放進玩家物品欄的第一個空格（URestaurantInventoryComponent::AddItem），然後自動變回「無」 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug")
	ERestaurantItem DebugGiveItem = ERestaurantItem::None;

	/** 打勾後下一個 Tick 會把每一格的世界座標印到 Output Log，然後自動取消 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug")
	bool bDebugLogSlotLocations = false;

	/** 勾一下：把目前凝視的目標、進度、進度圈距離印到 Output Log */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Log Gaze"))
	bool bDebugLogGaze = false;

	/** 勾一下：分數 +5（滿分 100 時不會變，請先扣分） */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Add Five"))
	bool bDebugAddFive = false;

	/** 勾一下：分數 -25 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Subtract Twenty Five"))
	bool bDebugSubtractTwentyFive = false;

	/** 勾一下：隨機放一個物品進物品欄 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Give Random Item"))
	bool bDebugGiveRandomItem = false;

	/**
	 * 勾一下：隨機放一個物品進物品欄，並從相機前方用 neil 的 AItemFlyout 飛進去（#43）。
	 * 那一格應該等東西飛到才換、才彈一下（不會提早）
	 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Give Item With Flyout"))
	bool bDebugGiveItemWithFlyout = false;

	/** 打勾時：沒有頭盔也把物品欄、配方卡放到左手（MotionControllerLeftGrip）旁邊，用來檢查 VR 的位置（#59） */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Force Hand Panels"))
	bool bDebugForceHandPanels = false;

	/** 不是 0 時：勾了 Debug Force Hand Panels 就假裝左手在相機的這個位置（cm，X 前、Y 右、Z 上），例如 (45, -15, -12)。0 = 用真的左手元件 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug")
	FVector DebugHandOffset = FVector::ZeroVector;

	/** 假左手的角度：模擬不同手把的 Grip 軸向，面板的位置應該都一樣 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug")
	FRotator DebugHandRotation = FRotator::ZeroRotator;

	/** 勾一下：清空目前選的格子 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Clear Selected Slot"))
	bool bDebugClearSelectedSlot = false;

	/** 勾一下：選下一格 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Select Next Slot"))
	bool bDebugSelectNextSlot = false;

	/** 勾一下：離相機最近、可以凝視的客人展開／收起完整點單（走 ian 的凝視介面 OnGazeTriggered／OnGazeEnd） */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Toggle Nearest Order"))
	bool bDebugToggleNearestOrder = false;

	/** 勾一下：離相機最近的客人受到 25 點傷害（UGameplayStatics::ApplyDamage，跟出拳一樣），血條會出現 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Damage Nearest Customer"))
	bool bDebugDamageNearestCustomer = false;

	/** 勾一下：離相機最近、等餐中的客人收到他點的菜（有點咖啡也一起給），跟 restaurant.Serve 一樣走 ACustomer::ReceiveItem */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Serve Nearest Customer"))
	bool bDebugServeNearestCustomer = false;

	/** 勾一下：離相機最近、等餐中的客人收到錯的菜，跟 restaurant.WrongItem 一樣 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Wrong Item Nearest Customer"))
	bool bDebugWrongItemNearestCustomer = false;

protected:
	virtual void BeginPlay() override;

private:
	void TryAttachToPlayerCamera();
	void UpdateInventoryPlacement();
	void BroadcastDisplayedItems();
	/** 開始選單、暫停選單、結算畫面開著的時候藏起物品欄（不會蓋住選單） */
	void UpdateInventoryVisibility();
	bool IsAnyMenuOpen() const;
	void UpdateGazePanel(float DeltaSeconds);
	URestaurantGazeComponent* GetPlayerGaze() const;
	UGazeRingWidget* GetGazeWidget() const;
	void UpdateWidgets(float DeltaSeconds);
	void ApplyDebugActions();
	void ApplyPanelTransform(UWidgetComponent* Panel, const FVector& Offset, float WorldWidth);
	USceneComponent* FindLeftHandController(APawn* Pawn) const;
	URatingBarWidget* GetRatingWidget() const;
	UInventoryBarWidget* GetInventoryWidget() const;
	class URestaurantInventoryComponent* GetPlayerInventory() const;
	class ACustomer* FindNearestCustomer(bool bMustBeGazeable) const;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|HUD")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|HUD")
	TObjectPtr<UWidgetComponent> RatingPanel;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|HUD")
	TObjectPtr<UWidgetComponent> InventoryPanel;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|HUD")
	TObjectPtr<UWidgetComponent> GazePanel;

	/** 假左手（DebugHandOffset），平常不用 */
	UPROPERTY()
	TObjectPtr<USceneComponent> DebugHand;

	TWeakObjectPtr<APawn> AttachedPawn;
	TWeakObjectPtr<UCameraComponent> AttachedCamera;
	TWeakObjectPtr<USceneComponent> InventoryAttachParent;
	bool bInventoryOnWrist = false;
	TArray<ERestaurantItem> LastDisplayedItems; // 上一幀每格顯示的物品，比對後廣播 OnDisplayedItemChanged
	TWeakObjectPtr<URestaurantGazeComponent> ReticleHiddenOn; // 已經關掉暫用準心的凝視元件
	float GazeRingDistance = 150.f;

	// Debug Give Item With Flyout：飛到的時候通知物品欄
	ERestaurantItem DebugFlyoutItem = ERestaurantItem::None;
	float DebugFlyoutLandIn = 0.f;
};
