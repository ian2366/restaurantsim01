// kuoyc：遊戲音效。WorldSubsystem，遊戲開始時自動建立，不用放進地圖、不用改別人的藍圖或程式。
//
// - 監聽別人程式已經公開的事件，有事件就播 URestaurantSoundSet 裡設定的音效：
//     客人（ian 的 ACustomer）：點餐、變黃、離開（道謝／生氣／給錯／被打倒）、扣血（拳頭聲＋慘叫）、進門門鈴
//     玩家（alex 的元件）：凝視觸發（只有選單按鈕和客人；冰箱、咖啡機有 neil 的音效）、光線指到東西、物品進物品欄、換格子
//     GameMode：加分、扣分、暫停、繼續、打開／收起配方畫面（跟換格子同一個音效）；關卡：開始營業、打烊提醒、過關、倒閉
//     背景音樂、環境音：遊戲開始就循環，暫停時變小聲，結束時淡出
// - 客人、拳頭、門鈴是 3D 音效（從那個位置發出來，VR 裡轉頭就知道在哪）；其他是 2D。
// - 廚房動作（切菜、洗碗、咖啡、冰箱）不在這裡：那是 neil 機器上的音效欄位，換成正式音效時在他的藍圖選檔案。
// - 主控台：restaurant.audio.Enable 0 關掉全部音效。
// - Log：LogRestaurantUI 的 Verbose 會印出每次播放（「Audio: play ...」）。

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UI/Audio/RestaurantSoundSet.h"
#include "Systems/Customer.h"
#include "Systems/RestaurantLevelSubsystem.h"
#include "RestaurantAudioSubsystem.generated.h"

class APawn;
enum class ERestaurantEnding : uint8;
class ARestaurantGameMode;
class UAudioComponent;
class URestaurantGazeComponent;
class URestaurantInventoryComponent;
class URestaurantPointerComponent;
class USoundAttenuation;
class USoundBase;
class USoundConcurrency;

UCLASS()
class RESTAURANTSIM01_API URestaurantAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

	/**
	 * 播一個事件的音效。
	 * @param bSpatial  true = 3D，從 Location 發出；false = 2D（暫停中也會播）
	 * @param PitchScale 額外的音高倍數（客人用來讓每個人聲音不一樣）
	 * @return 有沒有真的播（關掉、太頻繁、沒有音效檔都是 false）
	 */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Audio")
	bool PlayCue(ERestaurantSoundCue Cue, FVector Location, bool bSpatial, float VolumeScale = 1.f, float PitchScale = 1.f);

	/** 播結局音效（#36）：打人結局沒有音效檔時改播過關 */
	void PlayEndingCue(ERestaurantEnding Ending);

	/** 這個事件這一局播了幾次（測試用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Audio")
	int32 GetPlayCount(ERestaurantSoundCue Cue) const { return PlayCounts.FindRef(Cue); }

	/** 目前用的音效設定 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Audio")
	const URestaurantSoundSet* GetSoundSet() const { return SoundSet; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void LoadSounds();
	USoundBase* PickSound(const FRestaurantSoundEntry& Entry) const;
	void StartLoops();
	UAudioComponent* StartLoop(ERestaurantSoundCue Cue);
	void BindGameMode();
	void BindMenuButtons();
	void BindPawn(APawn* Pawn);
	void UnbindPawn();
	void BindCustomer(ACustomer* Customer);
	void HandleActorSpawned(AActor* Actor);
	void SetMusicDucked(bool bDucked);
	void HandleLevelOver(bool bCleared, ERestaurantEnding Ending);
	float GetCustomerPitch(const ACustomer* Customer) const;

	// 客人
	UFUNCTION() void HandleCustomerOrdered(ACustomer* Customer, ERestaurantItem Dish, bool bWantsCoffee);
	UFUNCTION() void HandleCustomerMood(ACustomer* Customer, ECustomerMood NewMood);
	UFUNCTION() void HandleCustomerHealth(ACustomer* Customer, float Health, float MaxHealth);
	UFUNCTION() void HandleCustomerLeft(ACustomer* Customer, ECustomerLeaveReason Reason);

	// 玩家
	UFUNCTION() void HandleGazeTriggered(UObject* Target);
	UFUNCTION() void HandleMenuButton(APawn* Viewer);
	UFUNCTION() void HandleHoverChanged(AActor* HoveredActor);
	UFUNCTION() void HandleInventoryChanged();
	UFUNCTION() void HandleSlotChanged(int32 SelectedSlot);

	// GameMode / 關卡
	UFUNCTION() void HandleRatingChanged(int32 NewRating, int32 Delta);
	UFUNCTION() void HandlePauseChanged(bool bPaused);
	UFUNCTION() void HandleRecipeVisibilityChanged(bool bVisible);
	UFUNCTION() void HandleGameOver();
	UFUNCTION() void HandleClosingStarted();
	UFUNCTION() void HandleLevelEnded(ERestaurantLevelState Result);

	// 循環播放（音效檔沒勾 Looping 也會重播）
	UFUNCTION() void HandleMusicFinished();
	UFUNCTION() void HandleAmbienceFinished();

	bool IsLevelRunning() const;
	int32 CountItems() const;

	bool bActive = false;
	bool bStartPlayed = false;
	bool bLevelOver = false;
	bool bMusicDucked = false;
	bool bMenusBound = false;
	int32 LastItemCount = 0;
	FDelegateHandle SpawnHandle;

	UPROPERTY(Transient)
	TObjectPtr<URestaurantSoundSet> SoundSet;

	/** 預先載入的音效（避免第一次播放卡頓） */
	UPROPERTY(Transient)
	TMap<FSoftObjectPath, TObjectPtr<USoundBase>> LoadedSounds;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Attenuation;

	UPROPERTY(Transient)
	TObjectPtr<USoundConcurrency> VoiceConcurrency;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AmbienceComponent;

	TWeakObjectPtr<ARestaurantGameMode> BoundGameMode;
	TWeakObjectPtr<APawn> BoundPawn;
	TWeakObjectPtr<URestaurantGazeComponent> BoundGaze;
	TWeakObjectPtr<URestaurantPointerComponent> BoundPointer;
	TWeakObjectPtr<URestaurantInventoryComponent> BoundInventory;

	TMap<TWeakObjectPtr<ACustomer>, float> LastHealth;
	TMap<ERestaurantSoundCue, double> LastPlayTime;
	TMap<ERestaurantSoundCue, int32> PlayCounts;
	TSet<ERestaurantSoundCue> WarnedMissing;
};
