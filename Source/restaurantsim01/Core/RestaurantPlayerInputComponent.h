// 餐廳玩法的按鍵（組長維護）。掛在 BP_RestaurantPawn 上。
// 不需要另外建 Input Action 資源：執行時自己建立 Input Action / Mapping Context，
// 按鍵可以在 Details 面板改。模板原本的移動、轉向、抓取不受影響。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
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

	/** 互動（右手光線指著東西時按） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TArray<FKey> InteractKeys;

	/** 物品欄選下一格 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TArray<FKey> NextSlotKeys;

	/** 物品欄選上一格 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TArray<FKey> PreviousSlotKeys;

	/** 選單鍵：暫停 / 繼續（ARestaurantGameMode::TogglePause）。暫停中也能按 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TArray<FKey> MenuKeys;

	/** 看配方：打開 / 關閉配方畫面（ARestaurantGameMode::ToggleRecipe）。不會暫停遊戲 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	TArray<FKey> RecipeKeys;

	/** 沒有 VR 頭盔時自動開啟電腦測試模式（URestaurantDesktopModeComponent：滑鼠轉視角、WASD 走路、E 互動） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	bool bEnableDesktopMode = true;

	/** Mapping Context 優先順序（比模板的 0 高，避免被蓋掉） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|Input")
	int32 MappingPriority = 1;

	/** 執行一次互動（按鍵會呼叫這個，藍圖也可以直接呼叫） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Input")
	bool Interact();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController);

	void Setup(APlayerController* PC);
	void Teardown();

	void OnInteract(const FInputActionValue& Value);
	void OnNextSlot(const FInputActionValue& Value);
	void OnPreviousSlot(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);
	void OnRecipe(const FInputActionValue& Value);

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
	TObjectPtr<UEnhancedInputComponent> InputComp;

	TWeakObjectPtr<APlayerController> BoundController;
};
