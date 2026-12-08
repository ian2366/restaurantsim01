// kuoyc：暫停選單（PLAN 6.1「選單鍵：開啟暫停選單」、第 8 節、#10）。
//
// - 由 URestaurantHUDSubsystem 在遊戲開始時自動生成（藏起來），不用放進地圖。
// - 綁 alex 的 ARestaurantGameMode::OnPauseChanged：暫停 → 出現在玩家正前方；繼續 → 收起。
//   選單鍵（Vive 左手 Menu、鍵盤 M）由 alex 的 URestaurantPlayerInputComponent 處理，這裡不碰按鍵。
// - 按鈕用 alex 的 URestaurantGazeButtonComponent（凝視選擇，不用手把）：
//     繼續（看 1 秒）→ SetRestaurantPaused(false)
//     重新開始（看 2 秒）→ 重新載入目前的地圖（跳過開始選單）
//     離開遊戲（看 2 秒）→ QuitGame（PIE 中是停止 Play）
//   重新開始、離開遊戲比較久，避免不小心選到。
// - Actor 勾了 Tick Even When Paused：alex 的凝視元件暫停中只認這種 Actor，所以不會凝視到冰箱、客人。
// - 位置：打開的那一刻，放在玩家眼睛高度、正前方 1.6 公尺（只看水平方向），之後固定在世界中不跟著頭動
//   （VR 比較不暈）。前方有牆擋住時會放近一點並等比例縮小，按鈕一定看得到、選得到。
//   打開時視線落在資訊列上（不是按鈕），不會一打開就誤選。
// - 收起時按鈕的碰撞全部關掉，不會擋到遊戲中的凝視、右手光線。
// - 字的大小以 HTC Vive 初代（每度約 10 像素）為準，見 UPauseMenuWidget。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PauseMenuActor.generated.h"

class APawn;
class ARestaurantGameMode;
class UPauseMenuWidget;
class URestaurantGazeButtonComponent;
class UWidgetComponent;

UCLASS(NotPlaceable, Transient)
class RESTAURANTSIM01_API ARestaurantPauseMenuActor : public AActor
{
	GENERATED_BODY()

public:
	ARestaurantPauseMenuActor();

	virtual void Tick(float DeltaSeconds) override;

	/** 選單離眼睛多遠（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PauseMenu", meta = (ClampMin = "30"))
	float MenuDistance = 160.f;

	/** 在 MenuDistance 時選單的寬度（cm）。放近時等比例縮小，看起來一樣大 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PauseMenu", meta = (ClampMin = "1"))
	float MenuWorldWidth = 78.f;

	/** 前方有牆時最近放多近（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PauseMenu", meta = (ClampMin = "20"))
	float MinMenuDistance = 60.f;

	/** 「繼續」要看幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PauseMenu", meta = (ClampMin = "0.2"))
	float ResumeDwellTime = 1.f;

	/** 「重新開始」「離開遊戲」要看幾秒（比較久，避免誤選） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|PauseMenu", meta = (ClampMin = "0.2"))
	float DangerousDwellTime = 2.f;

	UFUNCTION(BlueprintPure, Category = "Restaurant|PauseMenu")
	bool IsMenuOpen() const { return bOpen; }

	/** 按鈕在世界中的中心位置（測試、教學提示用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|PauseMenu")
	FVector GetButtonWorldLocation(int32 Index) const;

	// ---- 測試用（只在編輯器 / Development 版作用）：PIE 時在 Outliner 選 RestaurantPauseMenuActor_0 ----

	/** 勾一下：暫停（等於按選單鍵） */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Pause"))
	bool bDebugPause = false;

	/** 勾一下：等於凝視「繼續」看滿 */
	UPROPERTY(EditInstanceOnly, Transient, Category = "Restaurant|Debug", meta = (DisplayName = "Debug Press Resume"))
	bool bDebugPressResume = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void OpenMenu();
	void CloseMenu();
	void SetButtonsEnabled(bool bEnabled);
	void LayoutButtons(float Scale);
	void UpdateInfo();
	void UpdateGazeHighlight();
	void ApplyDebugActions();
	UPauseMenuWidget* GetMenuWidget() const;
	bool TryBindGameMode();

	UFUNCTION()
	void HandlePauseChanged(bool bPaused);

	UFUNCTION()
	void HandleResume(APawn* Viewer);

	UFUNCTION()
	void HandleRestart(APawn* Viewer);

	UFUNCTION()
	void HandleQuit(APawn* Viewer);

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|PauseMenu")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|PauseMenu")
	TObjectPtr<UWidgetComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|PauseMenu")
	TArray<TObjectPtr<URestaurantGazeButtonComponent>> Buttons;

	TWeakObjectPtr<ARestaurantGameMode> BoundGameMode;
	bool bOpen = false;
	bool bLeaving = false; // 已經按了重新開始／離開，不要再觸發
	bool bUnpauseNextTick = false; // 關卡結束後按了選單鍵：下一個 Tick 取消暫停
	float InfoTimer = 0.f;
};
