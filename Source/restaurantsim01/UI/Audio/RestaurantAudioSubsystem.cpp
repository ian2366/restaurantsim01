#include "UI/Audio/RestaurantAudioSubsystem.h"

#include "UI/PauseMenuActor.h"
#include "UI/RecipeViewActor.h"
#include "UI/ResultsActor.h"
#include "UI/RestaurantHUDSubsystem.h"
#include "UI/StartMenuActor.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeButtonComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantPointerComponent.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"

namespace RestaurantAudio
{
	static TAutoConsoleVariable<int32> CVarEnable(
		TEXT("restaurant.audio.Enable"), 1,
		TEXT("kuoyc 的遊戲音效：1 = 開（預設），0 = 全部關掉（背景音樂下次開始遊戲才會停）"));

	/** 客人語音的高度（客人原點在腳底） */
	constexpr float CustomerVoiceHeight = 150.f;
	/** 音樂音量變化的時間（秒） */
	constexpr float MusicFadeTime = 0.4f;
	constexpr float MusicEndFadeTime = 2.5f;
}

bool URestaurantAudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId URestaurantAudioSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(URestaurantAudioSubsystem, STATGROUP_Tickables);
}

void URestaurantAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!InWorld.GetAuthGameMode<ARestaurantGameMode>() || InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	bActive = true;

	// 音效設定：有 DA_RestaurantSounds 就用它，沒有就用類別預設值（/Game/UI/Audio/<前綴>_<事件>）
	SoundSet = LoadObject<URestaurantSoundSet>(nullptr, URestaurantSoundSet::AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	const bool bFromAsset = SoundSet != nullptr;
	if (!SoundSet)
	{
		SoundSet = NewObject<URestaurantSoundSet>(this, TEXT("DefaultRestaurantSounds"), RF_Transient);
	}
	LoadSounds();

	Attenuation = NewObject<USoundAttenuation>(this, TEXT("RestaurantAttenuation"), RF_Transient);
	FSoundAttenuationSettings& Settings = Attenuation->Attenuation;
	Settings.bAttenuate = true;
	Settings.bSpatialize = true;
	Settings.AttenuationShape = EAttenuationShape::Sphere;
	Settings.AttenuationShapeExtents = FVector(SoundSet->InnerRadius, 0.f, 0.f);
	Settings.FalloffDistance = SoundSet->FalloffDistance;
	Settings.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;

	VoiceConcurrency = NewObject<USoundConcurrency>(this, TEXT("RestaurantVoiceConcurrency"), RF_Transient);
	VoiceConcurrency->Concurrency.MaxCount = SoundSet->MaxCustomerVoices;
	VoiceConcurrency->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopOldest;

	if (URestaurantLevelSubsystem* Level = InWorld.GetSubsystem<URestaurantLevelSubsystem>())
	{
		Level->OnClosingStarted.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleClosingStarted);
		Level->OnLevelEnded.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleLevelEnded);
	}

	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &URestaurantAudioSubsystem::HandleActorSpawned));
	for (TActorIterator<ACustomer> It(&InWorld); It; ++It)
	{
		BindCustomer(*It);
	}

	BindGameMode();
	StartLoops();

	UE_LOG(LogRestaurantUI, Log, TEXT("Audio: ready in %s (%s, %d sounds loaded)"), *InWorld.GetMapName(),
		bFromAsset ? TEXT("DA_RestaurantSounds") : TEXT("default sound paths"), LoadedSounds.Num());
}

void URestaurantAudioSubsystem::Deinitialize()
{
	if (SpawnHandle.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			World->RemoveOnActorSpawnedHandler(SpawnHandle);
		}
		SpawnHandle.Reset();
	}
	for (UAudioComponent* Loop : { MusicComponent.Get(), AmbienceComponent.Get() })
	{
		if (Loop)
		{
			Loop->OnAudioFinished.RemoveAll(this);
			Loop->Stop();
		}
	}
	MusicComponent = nullptr;
	AmbienceComponent = nullptr;
	bActive = false;
	Super::Deinitialize();
}

void URestaurantAudioSubsystem::LoadSounds()
{
	for (const TPair<ERestaurantSoundCue, FRestaurantSoundEntry>& Pair : SoundSet->Cues)
	{
		for (const TSoftObjectPtr<USoundBase>& Variation : Pair.Value.Variations)
		{
			const FSoftObjectPath Path = Variation.ToSoftObjectPath();
			if (Path.IsNull() || LoadedSounds.Contains(Path))
			{
				continue;
			}
			if (USoundBase* Sound = Cast<USoundBase>(Path.TryLoad()))
			{
				LoadedSounds.Add(Path, Sound);
			}
		}
	}
}

USoundBase* URestaurantAudioSubsystem::PickSound(const FRestaurantSoundEntry& Entry) const
{
	TArray<USoundBase*, TInlineAllocator<4>> Candidates;
	for (const TSoftObjectPtr<USoundBase>& Variation : Entry.Variations)
	{
		if (const TObjectPtr<USoundBase>* Found = LoadedSounds.Find(Variation.ToSoftObjectPath()))
		{
			Candidates.Add(Found->Get());
		}
		else if (USoundBase* Live = Variation.Get())
		{
			Candidates.Add(Live);
		}
	}
	return Candidates.Num() > 0 ? Candidates[FMath::RandHelper(Candidates.Num())] : nullptr;
}

bool URestaurantAudioSubsystem::PlayCue(ERestaurantSoundCue Cue, FVector Location, bool bSpatial, float VolumeScale, float PitchScale)
{
	UWorld* World = GetWorld();
	if (!bActive || !World || !SoundSet || RestaurantAudio::CVarEnable.GetValueOnGameThread() == 0)
	{
		return false;
	}
	const FRestaurantSoundEntry* Entry = SoundSet->Cues.Find(Cue);
	if (!Entry)
	{
		return false;
	}

	const double Now = FPlatformTime::Seconds();
	if (const double* Last = LastPlayTime.Find(Cue); Last && Now - *Last < Entry->MinInterval)
	{
		return false;
	}

	USoundBase* Sound = PickSound(*Entry);
	const UEnum* CueEnum = StaticEnum<ERestaurantSoundCue>();
	if (!Sound)
	{
		if (!WarnedMissing.Contains(Cue))
		{
			WarnedMissing.Add(Cue);
			UE_LOG(LogRestaurantUI, Warning, TEXT("Audio: no sound for %s (expected %s)"),
				*CueEnum->GetNameStringByValue(static_cast<int64>(Cue)), *URestaurantSoundSet::GetDefaultSoundPath(Cue).ToString());
		}
		return false;
	}

	const ERestaurantSoundCategory Category = URestaurantSoundSet::GetCategory(Cue);
	const float Volume = Entry->Volume * SoundSet->GetCategoryVolume(Category) * SoundSet->MasterVolume * VolumeScale;
	const float Pitch = PitchScale * (1.f + FMath::FRandRange(-Entry->PitchJitter, Entry->PitchJitter));
	if (Volume <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	if (bSpatial)
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, Attenuation,
			Category == ERestaurantSoundCategory::Voice ? VoiceConcurrency.Get() : nullptr);
	}
	else
	{
		// 2D 當作 UI 音效：暫停中（暫停選單、開始選單）也會播
		UGameplayStatics::PlaySound2D(World, Sound, Volume, Pitch, 0.f, nullptr, nullptr, /*bIsUISound*/ true);
	}

	LastPlayTime.Add(Cue, Now);
	PlayCounts.FindOrAdd(Cue)++;
	UE_LOG(LogRestaurantUI, Verbose, TEXT("Audio: play %s (%s, volume %.2f, pitch %.2f)"),
		*CueEnum->GetNameStringByValue(static_cast<int64>(Cue)), bSpatial ? TEXT("3D") : TEXT("2D"), Volume, Pitch);
	return true;
}

void URestaurantAudioSubsystem::StartLoops()
{
	if (RestaurantAudio::CVarEnable.GetValueOnGameThread() == 0)
	{
		return;
	}
	MusicComponent = StartLoop(ERestaurantSoundCue::Music);
	if (MusicComponent)
	{
		MusicComponent->OnAudioFinished.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleMusicFinished);
	}
	AmbienceComponent = StartLoop(ERestaurantSoundCue::Ambience);
	if (AmbienceComponent)
	{
		AmbienceComponent->OnAudioFinished.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleAmbienceFinished);
	}
}

UAudioComponent* URestaurantAudioSubsystem::StartLoop(ERestaurantSoundCue Cue)
{
	const FRestaurantSoundEntry* Entry = SoundSet->Cues.Find(Cue);
	USoundBase* Sound = Entry ? PickSound(*Entry) : nullptr;
	if (!Sound)
	{
		return nullptr;
	}
	const float Volume = Entry->Volume * SoundSet->GetCategoryVolume(ERestaurantSoundCategory::Music) * SoundSet->MasterVolume;
	UAudioComponent* Loop = UGameplayStatics::CreateSound2D(GetWorld(), Sound, Volume, 1.f, 0.f, nullptr, false, /*bAutoDestroy*/ false);
	if (!Loop)
	{
		return nullptr;
	}
	Loop->bIsUISound = true; // 暫停中繼續播（只是變小聲）
	Loop->Play();
	PlayCounts.FindOrAdd(Cue)++;
	return Loop;
}

void URestaurantAudioSubsystem::HandleMusicFinished()
{
	if (MusicComponent && !bLevelOver)
	{
		MusicComponent->Play();
	}
}

void URestaurantAudioSubsystem::HandleAmbienceFinished()
{
	if (AmbienceComponent)
	{
		AmbienceComponent->Play();
	}
}

void URestaurantAudioSubsystem::SetMusicDucked(bool bDucked)
{
	if (bMusicDucked == bDucked || bLevelOver)
	{
		return;
	}
	bMusicDucked = bDucked;
	const float Scale = bDucked ? SoundSet->PausedMusicScale : 1.f;
	for (UAudioComponent* Loop : { MusicComponent.Get(), AmbienceComponent.Get() })
	{
		if (Loop)
		{
			Loop->AdjustVolume(RestaurantAudio::MusicFadeTime, Scale);
		}
	}
}

void URestaurantAudioSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bActive)
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!BoundGameMode.IsValid())
	{
		BindGameMode();
	}

	if (!bMenusBound)
	{
		BindMenuButtons();
	}

	APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
	if (Pawn != BoundPawn.Get())
	{
		BindPawn(Pawn);
	}

	// 開始營業：關卡進行中、而且沒有暫停（有開始選單時是按下開始的那一刻；跳過開始選單時是一開場）
	if (!bStartPlayed && IsLevelRunning())
	{
		const ARestaurantGameMode* GameMode = BoundGameMode.Get();
		if (GameMode && !GameMode->IsRestaurantPaused())
		{
			bStartPlayed = true;
			PlayCue(ERestaurantSoundCue::LevelStart, FVector::ZeroVector, false);
		}
	}
}

bool URestaurantAudioSubsystem::IsLevelRunning() const
{
	const UWorld* World = GetWorld();
	const URestaurantLevelSubsystem* Level = World ? World->GetSubsystem<URestaurantLevelSubsystem>() : nullptr;
	if (!Level)
	{
		return false;
	}
	const ERestaurantLevelState State = Level->GetLevelState();
	return State == ERestaurantLevelState::Playing || State == ERestaurantLevelState::Closing;
}

void URestaurantAudioSubsystem::BindGameMode()
{
	ARestaurantGameMode* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode<ARestaurantGameMode>() : nullptr;
	if (!GameMode)
	{
		return;
	}
	BoundGameMode = GameMode;
	GameMode->OnRatingChanged.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleRatingChanged);
	GameMode->OnPauseChanged.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandlePauseChanged);
	GameMode->OnRecipeVisibilityChanged.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleRecipeVisibilityChanged);
	GameMode->OnGameOver.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleGameOver);
}

void URestaurantAudioSubsystem::BindMenuButtons()
{
	// 開始、暫停、結算選單、配方畫面（URestaurantHUDSubsystem 生成）的按鈕：凝視看滿和光線＋扳機都會觸發這個事件
	int32 MenuCount = 0;
	int32 ButtonCount = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor->IsA<ARestaurantStartMenuActor>() && !Actor->IsA<ARestaurantPauseMenuActor>() && !Actor->IsA<ARestaurantResultsActor>()
			&& !Actor->IsA<ARestaurantRecipeViewActor>())
		{
			continue;
		}
		++MenuCount;
		TInlineComponentArray<URestaurantGazeButtonComponent*> Buttons(Actor);
		for (URestaurantGazeButtonComponent* Button : Buttons)
		{
			Button->OnGazeTriggeredEvent.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleMenuButton);
			++ButtonCount;
		}
	}
	if (MenuCount >= 3)
	{
		bMenusBound = true;
		UE_LOG(LogRestaurantUI, Log, TEXT("Audio: bound to %d menu buttons"), ButtonCount);
	}
}

void URestaurantAudioSubsystem::UnbindPawn()
{
	if (URestaurantGazeComponent* Gaze = BoundGaze.Get())
	{
		Gaze->OnGazeTriggered.RemoveAll(this);
	}
	if (URestaurantPointerComponent* Pointer = BoundPointer.Get())
	{
		Pointer->OnHoverChanged.RemoveAll(this);
	}
	if (URestaurantInventoryComponent* Inventory = BoundInventory.Get())
	{
		Inventory->OnInventoryChanged.RemoveAll(this);
		Inventory->OnSelectedSlotChanged.RemoveAll(this);
	}
	BoundGaze.Reset();
	BoundPointer.Reset();
	BoundInventory.Reset();
	BoundPawn.Reset();
}

void URestaurantAudioSubsystem::BindPawn(APawn* Pawn)
{
	UnbindPawn();
	if (!Pawn)
	{
		return;
	}
	BoundPawn = Pawn;
	if (URestaurantGazeComponent* Gaze = Pawn->FindComponentByClass<URestaurantGazeComponent>())
	{
		Gaze->OnGazeTriggered.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleGazeTriggered);
		BoundGaze = Gaze;
	}
	if (URestaurantPointerComponent* Pointer = Pawn->FindComponentByClass<URestaurantPointerComponent>())
	{
		Pointer->OnHoverChanged.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleHoverChanged);
		BoundPointer = Pointer;
	}
	if (URestaurantInventoryComponent* Inventory = Pawn->FindComponentByClass<URestaurantInventoryComponent>())
	{
		Inventory->OnInventoryChanged.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleInventoryChanged);
		Inventory->OnSelectedSlotChanged.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleSlotChanged);
		BoundInventory = Inventory;
	}
	LastItemCount = CountItems();
	UE_LOG(LogRestaurantUI, Log, TEXT("Audio: bound to %s (gaze %s, pointer %s, inventory %s)"), *Pawn->GetName(),
		BoundGaze.IsValid() ? TEXT("yes") : TEXT("no"), BoundPointer.IsValid() ? TEXT("yes") : TEXT("no"),
		BoundInventory.IsValid() ? TEXT("yes") : TEXT("no"));
}

int32 URestaurantAudioSubsystem::CountItems() const
{
	const URestaurantInventoryComponent* Inventory = BoundInventory.Get();
	if (!Inventory)
	{
		return 0;
	}
	int32 Count = 0;
	for (ERestaurantItem Item : Inventory->GetSlots())
	{
		Count += Item != ERestaurantItem::None ? 1 : 0;
	}
	return Count;
}

// ---------------------------------------------------------------- 客人

void URestaurantAudioSubsystem::HandleActorSpawned(AActor* Actor)
{
	if (ACustomer* Customer = Cast<ACustomer>(Actor))
	{
		BindCustomer(Customer);
		PlayCue(ERestaurantSoundCue::DoorBell, Customer->GetActorLocation(), true);
	}
}

void URestaurantAudioSubsystem::BindCustomer(ACustomer* Customer)
{
	if (!IsValid(Customer))
	{
		return;
	}
	Customer->OnOrdered.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleCustomerOrdered);
	Customer->OnMoodChanged.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleCustomerMood);
	Customer->OnHealthChanged.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleCustomerHealth);
	Customer->OnLeft.AddUniqueDynamic(this, &URestaurantAudioSubsystem::HandleCustomerLeft);
}

float URestaurantAudioSubsystem::GetCustomerPitch(const ACustomer* Customer) const
{
	// 每位客人固定一個音高（1 ± CustomerPitchVariation），聽起來像不同的人
	const uint32 Hash = Customer ? GetTypeHash(Customer->GetFName()) : 0u;
	const float Variation = SoundSet ? SoundSet->CustomerPitchVariation : 0.05f;
	const float Unit = static_cast<float>(Hash % 1001u) / 1000.f; // 0～1
	return 1.f + Variation * (Unit * 2.f - 1.f);
}

void URestaurantAudioSubsystem::HandleCustomerOrdered(ACustomer* Customer, ERestaurantItem Dish, bool bWantsCoffee)
{
	if (Customer)
	{
		PlayCue(ERestaurantSoundCue::CustomerOrder, Customer->GetActorLocation() + FVector(0.f, 0.f, RestaurantAudio::CustomerVoiceHeight), true, 1.f, GetCustomerPitch(Customer));
	}
}

void URestaurantAudioSubsystem::HandleCustomerMood(ACustomer* Customer, ECustomerMood NewMood)
{
	if (Customer && NewMood == ECustomerMood::Yellow)
	{
		PlayCue(ERestaurantSoundCue::CustomerImpatient, Customer->GetActorLocation() + FVector(0.f, 0.f, RestaurantAudio::CustomerVoiceHeight), true, 1.f, GetCustomerPitch(Customer));
	}
}

void URestaurantAudioSubsystem::HandleCustomerHealth(ACustomer* Customer, float Health, float MaxHealth)
{
	if (!Customer)
	{
		return;
	}
	const float Previous = LastHealth.Contains(Customer) ? LastHealth[Customer] : MaxHealth;
	LastHealth.Add(Customer, Health);
	if (Health >= Previous)
	{
		return;
	}
	const FVector Location = Customer->GetActorLocation() + FVector(0.f, 0.f, RestaurantAudio::CustomerVoiceHeight);
	PlayCue(ERestaurantSoundCue::PunchHit, Location, true);
	if (Health > 0.f)
	{
		PlayCue(ERestaurantSoundCue::CustomerHurt, Location, true, 1.f, GetCustomerPitch(Customer));
	}
}

void URestaurantAudioSubsystem::HandleCustomerLeft(ACustomer* Customer, ECustomerLeaveReason Reason)
{
	if (!Customer)
	{
		return;
	}
	LastHealth.Remove(Customer);

	ERestaurantSoundCue Cue;
	switch (Reason)
	{
	case ECustomerLeaveReason::Served:           Cue = ERestaurantSoundCue::CustomerThanks; break;
	case ECustomerLeaveReason::RanOutOfPatience: Cue = ERestaurantSoundCue::CustomerAngryLeave; break;
	case ECustomerLeaveReason::WrongItem:        Cue = ERestaurantSoundCue::CustomerWrongItem; break;
	case ECustomerLeaveReason::Killed:           Cue = ERestaurantSoundCue::CustomerKnockedOut; break;
	default: return; // 打烊被請走：不出聲
	}
	PlayCue(Cue, Customer->GetActorLocation() + FVector(0.f, 0.f, RestaurantAudio::CustomerVoiceHeight), true, 1.f, GetCustomerPitch(Customer));
}

// ---------------------------------------------------------------- 玩家

void URestaurantAudioSubsystem::HandleGazeTriggered(UObject* Target)
{
	// 看客人展開點單。選單按鈕在 HandleMenuButton；冰箱、咖啡機的按鈕已經有 neil 的音效
	if (Cast<ACustomer>(Target))
	{
		PlayCue(ERestaurantSoundCue::GazeConfirm, FVector::ZeroVector, false);
	}
}

void URestaurantAudioSubsystem::HandleMenuButton(APawn* Viewer)
{
	PlayCue(ERestaurantSoundCue::GazeConfirm, FVector::ZeroVector, false);
}

void URestaurantAudioSubsystem::HandleHoverChanged(AActor* HoveredActor)
{
	if (HoveredActor)
	{
		PlayCue(ERestaurantSoundCue::PointerHover, FVector::ZeroVector, false);
	}
}

void URestaurantAudioSubsystem::HandleInventoryChanged()
{
	const int32 Count = CountItems();
	if (Count > LastItemCount)
	{
		PlayCue(ERestaurantSoundCue::ItemPickup, FVector::ZeroVector, false);
	}
	LastItemCount = Count;
}

void URestaurantAudioSubsystem::HandleSlotChanged(int32 SelectedSlot)
{
	PlayCue(ERestaurantSoundCue::SlotSelect, FVector::ZeroVector, false);
}

// ---------------------------------------------------------------- GameMode / 關卡

void URestaurantAudioSubsystem::HandleRatingChanged(int32 NewRating, int32 Delta)
{
	if (bLevelOver || Delta == 0)
	{
		return;
	}
	PlayCue(Delta > 0 ? ERestaurantSoundCue::RatingUp : ERestaurantSoundCue::RatingDown, FVector::ZeroVector, false);
}

void URestaurantAudioSubsystem::HandlePauseChanged(bool bPaused)
{
	// 開始選單的開場暫停、結束後的暫停不出聲
	if (bLevelOver || !bStartPlayed || !IsLevelRunning())
	{
		return;
	}
	PlayCue(bPaused ? ERestaurantSoundCue::Pause : ERestaurantSoundCue::Resume, FVector::ZeroVector, false);
	SetMusicDucked(bPaused);
}

void URestaurantAudioSubsystem::HandleRecipeVisibilityChanged(bool bVisible)
{
	// 暫停、評分扣到 0 時 GameMode 會順便關掉配方畫面：那時有暫停、倒閉的音效，這裡不出聲。
	// 關卡結束後按看配方鍵（打不開，下一幀就關回去）也不出聲
	const ARestaurantGameMode* GameMode = BoundGameMode.Get();
	if (bLevelOver || !IsLevelRunning() || (GameMode && (GameMode->IsRestaurantPaused() || GameMode->IsGameOver())))
	{
		return;
	}
	PlayCue(ERestaurantSoundCue::SlotSelect, FVector::ZeroVector, false);
}

void URestaurantAudioSubsystem::HandleClosingStarted()
{
	PlayCue(ERestaurantSoundCue::ClosingBell, FVector::ZeroVector, false);
}

void URestaurantAudioSubsystem::HandleLevelEnded(ERestaurantLevelState Result)
{
	const bool bCleared = Result == ERestaurantLevelState::Cleared;
	ERestaurantEnding Ending = bCleared ? ERestaurantEnding::Cleared : ERestaurantEnding::Failed;
	if (const URestaurantHUDSubsystem* HUD = GetWorld() ? GetWorld()->GetSubsystem<URestaurantHUDSubsystem>() : nullptr)
	{
		if (const ARestaurantResultsActor* Results = HUD->GetResults())
		{
			Ending = Results->GetCurrentEnding(bCleared); // 跟結算畫面用同一套門檻
		}
	}
	HandleLevelOver(bCleared, Ending);
}

void URestaurantAudioSubsystem::HandleGameOver()
{
	HandleLevelOver(false, ERestaurantEnding::Failed);
}

void URestaurantAudioSubsystem::PlayEndingCue(ERestaurantEnding Ending)
{
	ERestaurantSoundCue Cue = ERestaurantSoundCue::LevelCleared;
	switch (Ending)
	{
	case ERestaurantEnding::Failed:  Cue = ERestaurantSoundCue::LevelFailed; break;
	case ERestaurantEnding::Villain: Cue = ERestaurantSoundCue::EndingVillain; break;
	case ERestaurantEnding::Police:  Cue = ERestaurantSoundCue::EndingPolice; break;
	case ERestaurantEnding::Legend:  Cue = ERestaurantSoundCue::EndingLegend; break;
	default: break;
	}
	if (!PlayCue(Cue, FVector::ZeroVector, false) && Cue != ERestaurantSoundCue::LevelCleared && Cue != ERestaurantSoundCue::LevelFailed)
	{
		PlayCue(ERestaurantSoundCue::LevelCleared, FVector::ZeroVector, false); // 還沒有專屬音效檔
	}
}

void URestaurantAudioSubsystem::HandleLevelOver(bool bCleared, ERestaurantEnding Ending)
{
	if (bLevelOver)
	{
		return;
	}
	PlayEndingCue(bCleared ? Ending : ERestaurantEnding::Failed);
	bLevelOver = true;
	if (MusicComponent)
	{
		MusicComponent->FadeOut(RestaurantAudio::MusicEndFadeTime, 0.f);
	}
	if (AmbienceComponent)
	{
		AmbienceComponent->AdjustVolume(RestaurantAudio::MusicEndFadeTime, 0.5f);
	}
}
