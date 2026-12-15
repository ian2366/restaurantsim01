// 冰箱自動開門（neil 維護）。#61 的參考影片：看著冰箱 → 門自己打開 → 看裡面的食材拿 → 不看了門自己關。
//
// 用法（BP_Fridge）：
//   1. Add Component → Fridge Door，放在門的正前方，Box Extent 蓋住兩扇門（玩家看門就會看到它）
//   2. 門（Static Mesh）加 Tag「FridgeDoor」：轉軸自動抓門的外側前緣，+Y 那扇往 +Yaw 開、-Y 那扇往 -Yaw 開
//   3. 只有開門時才出現的東西（裡面的層板、燈、食材）加 Tag「FridgeInside」；
//      Actor 上的 Glow Gaze Button（拿食材的鍵）會自動算進去，門關著時看不到也拿不到
//
// 流程：
//   - 看著門 DwellTime 秒（或雷射指著按扳機）→ 門彈開（有一點卡通的回彈），裡面的東西出現
//   - 看的過程中門會先「微微開一條縫」，玩家知道它要開了
//   - 開著的時候，只要玩家還面向冰箱（KeepOpenAngle 度以內）或雷射指著冰箱，就不關
//   - 不看冰箱 CloseDelay 秒後自己關上，門快蓋上時（HideInsideAngle）把裡面的東西藏起來

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Core/RestaurantGazeTarget.h"
#include "Core/RestaurantInteractable.h"
#include "FridgeDoorComponent.generated.h"

class APawn;
class URestaurantGazeComponent;
class USoundBase;
class UMaterialInterface;

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent, DisplayName = "Fridge Door"))
class RESTAURANTSIM01_API UFridgeDoorComponent : public UBoxComponent, public IRestaurantGazeTarget, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	UFridgeDoorComponent();

	/** 門的 Tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge")
	FName DoorTag = TEXT("FridgeDoor");

	/** 只有開門時才出現的東西的 Tag（Glow Gaze Button 會自動算進去） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge")
	FName InsideTag = TEXT("FridgeInside");

	/** 要看幾秒才開門（比拿食材的 1 秒短，看過去很快就開） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0.05"))
	float DwellTime = 0.4f;

	/** 提示文字 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge")
	FText GazeText;

	/** 門開幾度 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0", ClampMax = "170"))
	float OpenAngle = 105.f;

	/** 看的過程中門先開幾度（「快開了」的提示）；0 = 不開縫 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0"))
	float PeekAngle = 6.f;

	/** 開門要幾秒（含回彈） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0.05"))
	float OpenDuration = 0.5f;

	/** 關門要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0.05"))
	float CloseDuration = 0.35f;

	/** 開門回彈的程度（0 = 不彈；1.7 = 標準 back-out） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0"))
	float Overshoot = 1.4f;

	/** 關門時，門轉回到幾度以下就先把裡面藏起來（暫代的層板會凸出門外，要在門蓋上前藏好） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0"))
	float HideInsideAngle = 30.f;

	/** 不看冰箱幾秒後關門 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0"))
	float CloseDelay = 2.5f;

	/** 玩家視線和「看向冰箱」的夾角在幾度以內算還在看冰箱 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "1", ClampMax = "90"))
	float KeepOpenAngle = 40.f;

	/** 玩家離冰箱多遠以內才算在看（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "10"))
	float KeepOpenDistance = 450.f;

	/** 示範用：每隔幾秒自己開／關一次，開著的時候演一次「拿起食材」（截圖、Simulate 展示用；0 = 關閉） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge", meta = (ClampMin = "0"))
	float DemoInterval = 0.f;

	/** 開門時噴出來的冷氣白霧（材質要有 Glow 參數，例如 M_Neil_Mist）；空的 = 不噴 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge|Fx")
	TObjectPtr<UMaterialInterface> MistMaterial;

	/** 開門噴幾團白霧 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge|Fx", meta = (ClampMin = "0", ClampMax = "40"))
	int32 MistCount = 16;

	/** 開門時裡面的食材一個接一個彈出來，每個隔幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge|Fx", meta = (ClampMin = "0"))
	float PopInStagger = 0.05f;

	/** 看著冰箱（或裡面的食材）按扳機：馬上開門／馬上拿，不用等凝視時間 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge")
	bool bTriggerTakesGazedFood = true;

	/**
	 * 「看著＋按扳機」：Target 是玩家現在看著的東西。
	 * 是這台冰箱裡的食材 → 拿；是關著的門 → 開門。有做事回傳 true。
	 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Fridge")
	bool TakeGazed(APawn* Pawn, UObject* Target);

	/** 開門白霧現在還有幾團在飄（測試用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Fridge|Fx")
	int32 GetMistCount() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge")
	TObjectPtr<USoundBase> OpenSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|Fridge")
	TObjectPtr<USoundBase> CloseSound;

	/** 開門（已經開了就只是重新計時） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Fridge")
	void Open(APawn* Viewer);

	/** 關門 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Fridge")
	void Close();

	/** 是不是開著（或正在開） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Fridge")
	bool IsOpen() const { return bWantOpen; }

	/** 開門程度 0～1（不含回彈） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Fridge")
	float GetOpenAlpha() const { return OpenAlpha; }

	/** 裡面的東西現在有沒有出現 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Fridge")
	bool IsInsideShown() const { return bInsideShown; }

	/** 目前門轉了幾度（測試用；第一扇門） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Fridge")
	float GetCurrentDoorAngle() const { return CurrentAngle; }

	/** 找到幾扇門（測試用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Fridge")
	int32 GetDoorCount() const { return Doors.Num(); }

	// IRestaurantGazeTarget
	virtual bool CanGaze_Implementation(APawn* Viewer) const override;
	virtual float GetGazeDwellTime_Implementation() const override;
	virtual FText GetGazeText_Implementation(APawn* Viewer) const override;
	virtual void OnGazeBegin_Implementation(APawn* Viewer) override;
	virtual void OnGazeEnd_Implementation(APawn* Viewer) override;
	virtual void OnGazeTriggered_Implementation(APawn* Viewer) override;

	// IRestaurantInteractable（雷射指著按扳機也能開）
	virtual FText GetInteractionText_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* Instigator, ERestaurantItem HeldItem) override;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FDoor
	{
		TWeakObjectPtr<USceneComponent> Component;
		FVector BaseLocation = FVector::ZeroVector;
		FQuat BaseRotation = FQuat::Identity;
		FVector Hinge = FVector::ZeroVector; // 父元件座標
		float Sign = 1.f;
	};

	struct FInside
	{
		TWeakObjectPtr<USceneComponent> Component;
		ECollisionEnabled::Type Collision = ECollisionEnabled::NoCollision;
	};

	void CollectParts();
	void BindTrigger(APawn* Pawn);
	void OnTriggerPressed();
	void EmitMist(int32 Count, float Strength);
	void SetInsideShown(bool bShown);
	void ApplyDoorAngle(float Angle);
	bool IsViewerLookingAtFridge() const;
	float EaseOpen(float T) const;

	TArray<FDoor> Doors;
	TArray<FInside> Inside;
	TArray<TPair<TWeakObjectPtr<class ULightComponent>, float>> Lights;
	FBox OpeningBox = FBox(ForceInit); // 門關著時蓋住的範圍（父元件座標）

	UPROPERTY(Transient)
	TObjectPtr<class UNeilBurstComponent> Mist;

	TWeakObjectPtr<class UEnhancedInputComponent> BoundInput;
	uint32 TriggerHandle = 0;
	bool bMistDone = false;

	TWeakObjectPtr<APawn> LastViewer;
	TWeakObjectPtr<URestaurantGazeComponent> ViewerGaze;

	bool bWantOpen = false;
	bool bGazed = false;
	bool bInsideShown = true;
	float OpenAlpha = 0.f;   // 0 關 → 1 開（線性時間）
	float PeekAlpha = 0.f;   // 凝視進度造成的開縫
	float IdleTime = 0.f;
	float DemoTime = 0.f;
	int32 DemoTakeIndex = 0;
	float CurrentAngle = 0.f;
	ECollisionEnabled::Type ZoneCollision = ECollisionEnabled::QueryOnly;
};
