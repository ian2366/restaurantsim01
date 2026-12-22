// 餐廳玩法的按鍵（組長維護）。掛在 BP_RestaurantPawn 上。
//
// 按鍵設定在資源 /Game/Core/Input/IMC_Restaurant（Vive 手把 + 鍵盤），Input Action 是同資料夾的 IA_Restaurant_*。
// 這個 IMC 一定要列在 Project Settings → Enhanced Input → Default Mapping Contexts（Config/DefaultInput.ini）：
// OpenXR 只會為那裡列出的 IMC 建立手把動作，執行時才 NewObject 的 IMC 在頭盔上收不到任何手把按鍵（#19）。
//
// Vive 手把（#19，PLAN 6.1）：
//   右扳機 = 互動、右握把 = 下一格（手邊有東西時是用手抓／放，#31）、左握把 = 上一格、左 Menu = 暫停、右 Menu = 看配方、
//   左觸控板按下左／右 = 快速轉向、按住上／下 = 往那個方向走（這個元件處理）、右觸控板按下 = 瞬移（模板 IA_Move，在 IMC_RestaurantVR）
//
// 蘑菇頭＋ABXY 手把（Vive Focus 3／Cosmos，#19、#60）：Focus 3／Cosmos 的按鍵由 Plugins/RestaurantXRControllers 註冊，
// 執行環境不支援時用 OculusTouch_*（同樣是蘑菇頭＋ABXY）對應過去，另外也加了 ValveIndex_*：
//   右扳機 = 互動、左 Menu = 暫停、B = 看配方、
//   左蘑菇頭 = 平滑移動（像 WASD，方向照頭看的方向）、X／Y = 往左／往右轉 45°（Index 沒有 X／Y：左 A／右 A）、
//   右蘑菇頭左／右 = 物品欄上一格／下一格、右蘑菇頭往前推→放開 = 瞬移（IA_Move）、右握把 = 用手抓／放（URestaurantHandGrabComponent，#31）
//
// 蘑菇頭的動作都用 Axis1D，一個軸一個 IA：OpenXR 會把 Axis2D 的 IA 宣告成向量，綁不到 thumbstick/x、thumbstick/y。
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
class URestaurantHandGrabComponent;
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

	/** 觸控板上下位置（Axis1D，-1 下 ～ 1 上）：初代 Vive 按住觸控板上／下時走路 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> TrackpadYActionAsset;

	/** 往左轉一次（Boolean，左手 X） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> TurnLeftActionAsset;

	/** 往右轉一次（Boolean，左手 Y） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> TurnRightActionAsset;

	/** 平滑移動：左蘑菇頭前後（Axis1D，-1 後 ～ 1 前） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> MoveForwardActionAsset;

	/** 平滑移動：左蘑菇頭左右（Axis1D，-1 左 ～ 1 右） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> MoveRightActionAsset;

	/** 換物品欄：右蘑菇頭左右（Axis1D）。推過 SlotStickThreshold 換一格，回到中間才能再換 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> SlotStickActionAsset;

	/** 用手抓：右握把（Boolean）。按下抓、鬆開放（URestaurantHandGrabComponent） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TSoftObjectPtr<UInputAction> GrabActionAsset;

	/** 平滑移動：蘑菇頭推到底的速度（公分/秒），推一半就走慢一點 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Input", meta = (ClampMin = "0"))
	float MoveSpeed = 200.f;

	/** 平滑移動：蘑菇頭推不到這麼多不動（0～1），避免放著時飄移 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input", meta = (ClampMin = "0", ClampMax = "0.9"))
	float MoveDeadZone = 0.2f;

	/** 平滑移動：身體的半徑（公分），撞到櫃台、牆、客人會停下來或沿著滑 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input", meta = (ClampMin = "1"))
	float MoveBodyRadius = 25.f;

	/**
	 * 右蘑菇頭往旁邊推多遠才換一格（0～1）。
	 * 同一支蘑菇頭往前推是瞬移（IMC_RestaurantVR 的 DeadZone 0.2，12/22 ian 從 0.6 調回原本的靈敏度），
	 * 所以往旁邊推時如果偏上超過 0.2 也會出現瞬移落點；誤觸太多就把 DeadZone 調高。
	 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input", meta = (ClampMin = "0.1", ClampMax = "1"))
	float SlotStickThreshold = 0.75f;

	/** 右蘑菇頭回到多中間才能再換一格（0～1，要比 SlotStickThreshold 小） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input", meta = (ClampMin = "0", ClampMax = "1"))
	float SlotStickResetThreshold = 0.3f;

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
	 * 平滑移動一步。Input：X = 右、Y = 前（-1～1，會套用 MoveDeadZone），方向照頭（相機）看的方向。
	 * 撞到東西會停下來或沿著滑。有移動回傳 true。按鍵每幀會呼叫，藍圖／測試也可以直接呼叫。
	 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Input")
	bool SmoothMove(FVector2D Input, float DeltaTime);

	/**
	 * 把 Owner 水平移動 Delta，用一個膠囊（腳到腰，中心在 Feet 上方）檢查碰撞，斜著撞會沿著牆滑。有移動回傳 true。
	 * 電腦測試模式的 WASD 也用這個。
	 */
	static bool MoveWithCollision(AActor* Owner, const FVector& Feet, const FVector& Delta, float BodyRadius);

	/**
	 * 右蘑菇頭左右推的值（每次輸入更新時呼叫）：推過門檻且已回過中間 → 回傳 1（下一格）或 -1（上一格），其他回傳 0。
	 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Input")
	int32 UpdateSlotStick(float StickX);

	/** 初代 Vive：觸控板按在這個位置是不是要走路（按在上／下側）。按在左／右側是轉向，中間不動 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Input")
	bool IsTrackpadMovePress(FVector2D Trackpad) const;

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
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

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
	void OnGrab(const FInputActionValue& Value);
	void OnGrabReleased(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);
	void OnRecipe(const FInputActionValue& Value);
	void OnTurnPress(const FInputActionValue& Value);
	void OnTurnReleased(const FInputActionValue& Value);
	void OnTurnLeft(const FInputActionValue& Value);
	void OnTurnRight(const FInputActionValue& Value);
	void OnSlotStick(const FInputActionValue& Value);
	void OnSlotStickReleased(const FInputActionValue& Value);

	/** 讀一個 Axis1D 動作現在的值；動作沒載入回傳 0 */
	float GetAxisValue(const UInputAction* Action) const;

	/** 記錄頭盔、OpenXR 執行環境和左右手把的 interaction profile（換了才再記一次），方便看實機用了哪組按鍵 */
	void LogXRDevices();

	URestaurantInventoryComponent* GetInventory() const;
	URestaurantPointerComponent* GetPointer() const;
	URestaurantHandGrabComponent* GetHandGrab() const;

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
	TObjectPtr<UInputAction> TrackpadYAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TurnLeftAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> TurnRightAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveForwardAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveRightAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SlotStickAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> GrabAction;

	UPROPERTY(Transient)
	TObjectPtr<UEnhancedInputComponent> InputComp;

	TWeakObjectPtr<APlayerController> BoundController;
	bool bUsingInputAssets = false;

	/** 每 0.1 秒檢查頭盔開始顯示了沒，開始了就 SnapOwnerToFloor 一次 */
	void CheckVRStartup();
	FTimerHandle VRStartupTimer;
	float VRStartupElapsed = 0.f;

	/** 右蘑菇頭換格：已經換過、等回到中間 */
	bool bSlotStickLatched = false;

	/** 初代 Vive：正按住觸控板上／下側走路 */
	bool bTrackpadMoving = false;

	FTimerHandle XRDeviceLogTimer;
	float XRDeviceLogElapsed = 0.f;
	FString LoggedLeftProfile;
	FString LoggedRightProfile;
};
