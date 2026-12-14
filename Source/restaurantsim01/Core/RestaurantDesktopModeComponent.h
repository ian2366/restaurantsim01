// 電腦測試模式（組長維護）。沒有 VR 頭盔時，用鍵盤滑鼠測試餐廳玩法。
// 不用手動掛：URestaurantPlayerInputComponent 在 BeginPlay 偵測到沒有頭盔時會自動加上這個元件。
// 有頭盔（VR Preview、Vive）時完全不會啟動。
// 打包版：SteamVR 可能比遊戲第一幀晚準備好，頭盔有接時會先等 HmdStartupWaitSeconds 秒；
// 已經進了電腦測試模式、之後頭盔才開始顯示 → 自動退出，相機和光線還原（#19）。
//
// 操作：
//   滑鼠          轉視角
//   W A S D       走路（Shift 加速）
//   E             互動（等於右手扳機）：光線改從畫面正中央射出
//   左鍵           出拳（打畫面中央的客人，傷害跟揮拳元件一樣）
//   Tab / Q       物品欄下一格 / 上一格；1～5 直接選格子
//   R             看配方（等於右手選單鍵）；M 暫停（等於左手選單鍵）
// 畫面左上角會顯示：目前指著什麼、物品欄內容。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RestaurantDesktopModeComponent.generated.h"

class APlayerController;
class UCameraComponent;
class URestaurantInventoryComponent;
class URestaurantPointerComponent;
class USceneComponent;

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantDesktopModeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URestaurantDesktopModeComponent();

	/** 沒有頭盔時，眼睛離地面的高度（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Desktop")
	float EyeHeight = 165.f;

	/** 走路速度（公分/秒），按住 Shift 乘以 RunMultiplier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Desktop")
	float WalkSpeed = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Desktop")
	float RunMultiplier = 2.f;

	/** 滑鼠靈敏度（度/每單位滑鼠移動） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Desktop")
	float MouseSensitivity = 1.f;

	/** 左鍵出拳的距離（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Desktop")
	float PunchRange = 150.f;

	/** 走路時身體的半徑（公分），撞到櫃台、牆會停下來 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Desktop")
	float BodyRadius = 25.f;

	/** 畫面左上角顯示指著的物件和物品欄 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Desktop")
	bool bShowHelpText = true;

	/** 打包版／Standalone：頭盔有接、但還沒開始顯示時，最多等幾秒才進電腦測試模式（編輯器 Play 不等） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Desktop", meta = (ClampMin = "0"))
	float HmdStartupWaitSeconds = 15.f;

	/** 目前是不是用 VR 頭盔在看（VR Preview、Vive = true；一般 Play = false） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Desktop")
	static bool IsVRActive();

	/** 有沒有接頭盔（OpenXR 找得到頭盔，但不一定已經開始顯示） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Desktop")
	static bool IsHMDConnected();

	/** 目前是否在電腦測試模式（沒有頭盔） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Desktop")
	bool IsDesktopModeActive() const { return bActive; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	bool TryActivate(float DeltaTime);
	/** 頭盔晚開始顯示：退出電腦測試模式，把相機、光線、暫停設定還原成 TryActivate 之前的樣子 */
	void Deactivate();
	void UpdateLook(APlayerController* PC);
	void UpdateMove(APlayerController* PC, float DeltaTime);
	void UpdateKeys(APlayerController* PC);
	void Punch();
	void DrawHud() const;

	APlayerController* GetPlayerController() const;
	FRotator GetViewRotation() const;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<URestaurantPointerComponent> Pointer;

	UPROPERTY(Transient)
	TObjectPtr<URestaurantInventoryComponent> Inventory;

	bool bActive = false;
	float Yaw = 0.f;
	float Pitch = 0.f;

	/** 已經等頭盔多久（秒） */
	float HmdWaitElapsed = 0.f;

	// TryActivate 改動前的狀態，Deactivate 用來還原
	FTransform SavedCameraRelative;
	TWeakObjectPtr<USceneComponent> SavedPointerParent;
	FName SavedPointerSocket;
	FTransform SavedPointerRelative;
	bool bSavedShowBeam = true;
	float SavedPointerMaxDistance = 0.f;
	bool bSavedFullTickWhenPaused = false;
};
