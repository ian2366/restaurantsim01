// 餐廳玩法的按鍵（組長維護）。掛在 BP_RestaurantPawn 上。
//
// 按鍵設定在資源 /Game/Core/Input/IMC_Restaurant（Vive 手把 + 鍵盤），Input Action 是同資料夾的 IA_Restaurant_*。
// 這個 IMC 一定要列在 Project Settings → Enhanced Input → Default Mapping Contexts（Config/DefaultInput.ini）：
// OpenXR 只會為那裡列出的 IMC 建立手把動作，執行時才 NewObject 的 IMC 在頭盔上收不到任何手把按鍵（#19）。
//
// Vive 手把（#19，PLAN 6.1）：
//   右扳機 = 互動、右握把 = 下一格、左握把 = 上一格、左 Menu = 暫停、右 Menu = 看配方、
//   左觸控板按下左／右 = 快速轉向（這個元件處理）、右觸控板按下 = 瞬移（模板 IA_Move，在 IMC_RestaurantVR）
//
// 蘑菇頭＋ABXY 手把（Vive Focus 3／Cosmos，#19）：UE 內建 OpenXR 沒有這兩支的按鍵，
// 所以用 OculusTouch_*（同樣是蘑菇頭＋ABXY）讓執行環境對應過去，另外也加了 ValveIndex_*：
//   右扳機 = 互動、右握把 = 下一格、左握把 = 上一格、左 Menu = 暫停、B = 看配方、
//   左蘑菇頭左／右 = 快速轉向（IA_Restaurant_TurnStick，這個元件處理）、右蘑菇頭往前推→放開 = 瞬移（IA_Move）
// 實際用了哪個 interaction profile 會寫在 log：「RestaurantPlayerInput: left/right controller profile ...」

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RestaurantPlayerInputComponent.generated.h"

class AController;
class APawn;
class APlayerController;
class UEnhancedInputComponent;
class UInputAction;
class UInputMappingContext;
class URestaurantInventoryComponent;
class URestaurantPointerComponent;
struct FInputActionValue;

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantPlayerInputComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URestaurantPlayerInputComponent();

	/** 餐廳按鍵的 Mapping Context（必須也列在 Default Mapping Contexts 裡，頭盔才收得到） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputMappingContext> MappingContextAsset;

	/** 互動（右手光線指著東西時按）。暫停中也會觸發（選暫停選單） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> InteractActionAsset;

	/** 物品欄選下一格 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> NextSlotActionAsset;

	/** 物品欄選上一格 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> PreviousSlotActionAsset;

	/** 選單鍵：暫停 / 繼續（ARestaurantGameMode::TogglePause）。暫停中也會觸發 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> MenuActionAsset;

	/** 看配方：打開 / 關閉配方畫面（ARestaurantGameMode::ToggleRecipe）。不會暫停遊戲 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> RecipeActionAsset;

	/** 快速轉向：按下觸控板（Boolean） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> TurnPressActionAsset;

	/** 快速轉向：觸控板左右位置（Axis1D，-1 左 ～ 1 右） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> TurnAxisActionAsset;

	/** 快速轉向：蘑菇頭左右（Axis1D，-1 左 ～ 1 右）。推過 TurnStickThreshold 轉一次，回到中間才能再轉。沒有這個資源也能玩（只是不能用蘑菇頭轉） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> TurnStickActionAsset;

	/** 蘑菇頭推多遠才轉（0～1） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input", meta = (ClampMin = "0.1", ClampMax = "1"))
	float TurnStickThreshold = 0.7f;

	/** 蘑菇頭回到多中間才能再轉一次（0～1，要比 TurnStickThreshold 小） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input", meta = (ClampMin = "0", ClampMax = "1"))
	float TurnStickResetThreshold = 0.3f;

	/** 快速轉向一次轉幾度（模板也是 45） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input", meta = (ClampMin = "1", ClampMax = "180"))
	float SnapTurnDegrees = 45.f;

	/** 觸控板按在左右兩側多遠才算轉向（0～1，中間按下不轉） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input", meta = (ClampMin = "0", ClampMax = "1"))
	float TurnTrackpadThreshold = 0.4f;

	/** 沒有 VR 頭盔時自動開啟電腦測試模式（URestaurantDesktopModeComponent：滑鼠轉視角、WASD 走路、E 互動） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	bool bEnableDesktopMode = true;

	/**
	 * VR：頭盔開始顯示時，把玩家（Pawn 原點）放到腳下的地板上。
	 * BP_RestaurantPawn 用地板當追蹤原點（LocalFloor），Pawn 原點如果離地（PlayerStart 通常離地約 90cm），
	 * 眼睛就會變成「真實身高 + 離地高度」（#19 打包版卡天花板）。
	 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	bool bSnapToFloorInVR = true;

	/** Mapping Context 優先順序（比模板的 0 高，避免被蓋掉） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	int32 MappingPriority = 1;

	/** 執行一次互動（按鍵會呼叫這個，藍圖也可以直接呼叫） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Input")
	bool Interact();

	/** 以頭（相機）為中心轉身。正數往右、負數往左 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Input")
	void SnapTurn(float Degrees);

	/**
	 * 蘑菇頭左右推的值（每次輸入更新時呼叫）要轉幾度：推過門檻且已回過中間 → 轉一次；回到中間 → 下次可以再轉。
	 * 不轉回傳 0。藍圖／測試也可以直接呼叫。
	 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Input")
	float UpdateTurnStick(float StickX);

	/** 觸控板按下時的位置要轉幾度：中間（小於門檻）回傳 0 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Input")
	float GetSnapTurnDegreesForTrackpad(float TrackpadX) const;

	/** 把玩家（Pawn 原點）移到正下方的地板；有移動回傳 true。VR 開始顯示時會自動呼叫一次（bSnapToFloorInVR） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Input")
	bool SnapOwnerToFloor();

	/** 是否用了 IMC_Restaurant 資源（false = 資源載入失敗，只剩執行時建立的鍵盤按鍵，頭盔收不到） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Input")
	bool IsUsingInputAssets() const { return bUsingInputAssets; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	bool LoadInputAssets();
	void BuildFallbackInput();

	void Setup(APlayerController* PC);
	void Teardown();

	void OnInteract(const FInputActionValue& Value);
	void OnNextSlot(const FInputActionValue& Value);
	void OnPreviousSlot(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);
	void OnRecipe(const FInputActionValue& Value);
	void OnTurnPress(const FInputActionValue& Value);
	void OnTurnStick(const FInputActionValue& Value);
	void OnTurnStickReleased(const FInputActionValue& Value);

	/** 記錄頭盔、OpenXR 執行環境和左右手把的 interaction profile（換了才再記一次），方便看實機用了哪組按鍵 */
	void LogXRDevices();

	URestaurantInventoryComponent* GetInventory() const;
	URestaurantPointerComponent* GetPointer() const;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextSlotAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PreviousSlotAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RecipeAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TurnPressAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TurnAxisAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TurnStickAction;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> InputComp;

	TWeakObjectPtr<APlayerController> BoundController;
	bool bUsingInputAssets = false;

	/** 每 0.1 秒檢查頭盔開始顯示了沒，開始了就 SnapOwnerToFloor 一次 */
	void CheckVRStartup();
	FTimerHandle VRStartupTimer;
	float VRStartupElapsed = 0.f;

	/** 蘑菇頭轉向：已經轉過、等回到中間 */
	bool bTurnStickLatched = false;

	FTimerHandle XRDeviceLogTimer;
	float XRDeviceLogElapsed = 0.f;
	FString LoggedLeftProfile;
	FString LoggedRightProfile;
};
