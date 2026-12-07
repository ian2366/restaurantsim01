// kuoyc：VR 用的 3D HUD。由 URestaurantHUDSubsystem 在遊戲開始時自動生成，不用放進地圖。
//
// - 自己找玩家 Pawn 的 UCameraComponent 並掛上去，所以跟著視線移動（VR 頭盔、桌面模式都一樣）。
//   Pawn 晚一點才生成、或中途換 Pawn 都會自動重新掛。
// - 所有 WidgetComponent 都是 World Space、沒有碰撞：凝視射線、右手光線、桌面準心都會直接穿過。
// - 目前只有評分條（相機前方偏左上）。之後的物品欄等 UI 也加在這裡。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RestaurantHUDActor.generated.h"

class APawn;
class UCameraComponent;
class UWidgetComponent;

UCLASS(NotPlaceable, Transient)
class RESTAURANTSIM01_API ARestaurantHUDActor : public AActor
{
	GENERATED_BODY()

public:
	ARestaurantHUDActor();

	virtual void Tick(float DeltaSeconds) override;

	/** 評分條相對於相機的位置（cm）：X 前方、Y 右方、Z 上方。預設：前 80、左 32、上 20 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD")
	FVector RatingPanelOffset = FVector(80.f, -32.f, 20.f);

	/** 評分條在世界中的寬度（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|HUD", meta = (ClampMin = "1"))
	float RatingPanelWorldWidth = 22.f;

	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	UWidgetComponent* GetRatingPanel() const { return RatingPanel; }

	/** 目前掛著的相機（還沒找到時是 nullptr） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	UCameraComponent* GetAttachedCamera() const { return AttachedCamera.Get(); }

	// ---- 測試用（只在編輯器 / Development 版作用，Shipping 版不會改分數） ----
	// 不用 console 也能測評分條：PIE 時在 Outliner 選 RestaurantHUDActor_0，在 Details 的 Restaurant|Debug 操作。

	/** 填入非 0 的數字（例如 5 或 -25），下一個 Tick 會呼叫 ARestaurantGameMode::AddRating，然後自動歸零 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug")
	int32 DebugRatingDelta = 0;

	/** 測試按鈕：分數 +5（滿分 100 時不會變，請先扣分） */
	UFUNCTION(CallInEditor, Category = "Restaurant|Debug")
	void DebugAddFive() { DebugRatingDelta = 5; }

	/** 測試按鈕：分數 -25 */
	UFUNCTION(CallInEditor, Category = "Restaurant|Debug")
	void DebugSubtractTwentyFive() { DebugRatingDelta = -25; }

protected:
	virtual void BeginPlay() override;

private:
	void TryAttachToPlayerCamera();
	void ApplyDebugRatingDelta();
	void ApplyPanelTransform(UWidgetComponent* Panel, const FVector& Offset, float WorldWidth, const FVector2D& DrawSize);

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|HUD")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|HUD")
	TObjectPtr<UWidgetComponent> RatingPanel;

	TWeakObjectPtr<APawn> AttachedPawn;
	TWeakObjectPtr<UCameraComponent> AttachedCamera;
};
