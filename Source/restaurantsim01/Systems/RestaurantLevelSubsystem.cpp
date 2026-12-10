#include "Systems/RestaurantLevelSubsystem.h"

#include "Engine/World.h"
#include "TimerManager.h"
#include "Core/RestaurantGameMode.h"
#include "Systems/RestaurantDebug.h"

void URestaurantLevelSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LevelTimer);
	}
	Super::Deinitialize();
}

bool URestaurantLevelSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

ARestaurantGameMode* URestaurantLevelSubsystem::GetRestaurantGameMode() const
{
	return ARestaurantGameMode::GetRestaurantGameMode(GetWorld());
}

void URestaurantLevelSubsystem::StartLevel()
{
	UWorld* World = GetWorld();
	if (!World || LevelState == ERestaurantLevelState::Playing)
	{
		return; // 已經在進行中（例如場景裡放了兩個 Spawner）就不要重來
	}
	LevelState = ERestaurantLevelState::Playing;

	// 新的一關：統計歸零
	ServedCount = 0;
	RanOutCount = 0;
	WrongItemCount = 0;
	KilledCount = 0;
	UncleanedStainCount = 0;
	bClearedByServedCount = false;
	LevelStartTime = World->GetTimeSeconds();
	LevelEndTime = LevelStartTime;

	if (ARestaurantGameMode* GameMode = GetRestaurantGameMode())
	{
		GameMode->OnGameOver.AddUniqueDynamic(this, &URestaurantLevelSubsystem::HandleGameOver);
	}
	else
	{
		// 地圖的 World Settings → GameMode Override 設成了別的 GameMode，就不會有評分
		RestaurantDebug::Print(TEXT("WARNING: GameMode is not BP_RestaurantGameMode, rating will not work"), FColor::Red);
	}

	World->GetTimerManager().SetTimer(LevelTimer, this, &URestaurantLevelSubsystem::OnLevelTimerElapsed, LevelDuration, false);
	RestaurantDebug::Print(FString::Printf(TEXT("Level started: %.0f seconds, rating %d"), LevelDuration, GetRating()), FColor::White);
}

float URestaurantLevelSubsystem::GetRemainingTime() const
{
	const UWorld* World = GetWorld();
	if (!World || !IsPlaying())
	{
		return 0.f;
	}
	return FMath::Max(World->GetTimerManager().GetTimerRemaining(LevelTimer), 0.f);
}

void URestaurantLevelSubsystem::SetRemainingTime(float Seconds)
{
	UWorld* World = GetWorld();
	if (!World || !IsPlaying())
	{
		return;
	}
	World->GetTimerManager().SetTimer(LevelTimer, this, &URestaurantLevelSubsystem::OnLevelTimerElapsed, FMath::Max(Seconds, 0.01f), false);
}

float URestaurantLevelSubsystem::GetElapsedTime() const
{
	switch (LevelState)
	{
	case ERestaurantLevelState::NotStarted:
		return 0.f;
	case ERestaurantLevelState::Playing:
	case ERestaurantLevelState::Closing:
	{
		const UWorld* World = GetWorld();
		return World ? static_cast<float>(World->GetTimeSeconds() - LevelStartTime) : 0.f;
	}
	default:
		return static_cast<float>(LevelEndTime - LevelStartTime); // 結束了：停在結束那一刻
	}
}

void URestaurantLevelSubsystem::ReportCustomerServed()
{
	if (!IsInProgress())
	{
		return; // 關卡結束後場上剩下的客人不再影響分數和統計（打烊中照算）
	}
	++ServedCount;
	if (ARestaurantGameMode* GameMode = GetRestaurantGameMode())
	{
		const int32 Old = GameMode->GetRating();
		GameMode->ReportCustomerServed();
		RestaurantDebug::Print(FString::Printf(TEXT("Rating %d -> %d"), Old, GameMode->GetRating()), FColor::White);
	}

	// 企劃（#36）：服務完成第 ClearServedCount 位的那一刻直接過關（打烊中也一樣）
	if (ClearServedCount > 0 && ServedCount >= ClearServedCount && IsInProgress())
	{
		bClearedByServedCount = true;
		RestaurantDebug::Print(FString::Printf(TEXT("%d customers served: level cleared early"), ServedCount), FColor::Magenta);
		EndLevel(ERestaurantLevelState::Cleared);
	}
}

void URestaurantLevelSubsystem::ReportBloodStainNotCleaned(int32 Penalty)
{
	if (!IsInProgress() || Penalty <= 0)
	{
		return;
	}
	++UncleanedStainCount; // 計數要在扣分之前：扣到 0 會馬上結束關卡
	if (ARestaurantGameMode* GameMode = GetRestaurantGameMode())
	{
		const int32 Old = GameMode->GetRating();
		GameMode->AddRating(-Penalty);
		RestaurantDebug::Print(FString::Printf(TEXT("Blood stain not cleaned: rating %d -> %d"), Old, GameMode->GetRating()), FColor::Orange);
	}
}

void URestaurantLevelSubsystem::ReportCustomerKilled()
{
	if (!IsInProgress())
	{
		return;
	}
	++KilledCount; // 企劃：打倒客人不扣店家分數
}

void URestaurantLevelSubsystem::ReportCustomerFailed(ECustomerLeaveReason Reason)
{
	if (!IsInProgress())
	{
		return;
	}
	switch (Reason)
	{
	case ECustomerLeaveReason::RanOutOfPatience: ++RanOutCount;    break;
	case ECustomerLeaveReason::WrongItem:        ++WrongItemCount; break;
	default: break;
	}
	// 計數要在扣分之前：扣到 0 時會馬上結束關卡，結算畫面要看到最後這一次
	if (ARestaurantGameMode* GameMode = GetRestaurantGameMode())
	{
		const int32 Old = GameMode->GetRating();
		GameMode->ReportCustomerFailed(); // 扣到 0 時 GameMode 會發 OnGameOver → HandleGameOver
		RestaurantDebug::Print(FString::Printf(TEXT("Rating %d -> %d"), Old, GameMode->GetRating()), FColor::White);
	}
}

int32 URestaurantLevelSubsystem::GetRating() const
{
	const ARestaurantGameMode* GameMode = GetRestaurantGameMode();
	return GameMode ? GameMode->GetRating() : -1;
}

void URestaurantLevelSubsystem::OnLevelTimerElapsed()
{
	if (!IsPlaying())
	{
		return;
	}
	// 時間到 → 打烊：不再來客人、排隊的離開（Spawner 處理），座位上的服務完才過關
	LevelState = ERestaurantLevelState::Closing;
	RestaurantDebug::Print(TEXT("TIME UP! Closing: serve the seated customers"), FColor::Magenta);
	OnClosingStarted.Broadcast();
}

void URestaurantLevelSubsystem::FinishClosing()
{
	if (IsClosing())
	{
		EndLevel(ERestaurantLevelState::Cleared); // 座位上的客人都走了：過關
	}
}

void URestaurantLevelSubsystem::HandleGameOver()
{
	// 企劃：評分扣到 0 就失敗
	EndLevel(ERestaurantLevelState::Failed);
}

void URestaurantLevelSubsystem::EndLevel(ERestaurantLevelState Result)
{
	if (!IsInProgress())
	{
		return;
	}
	LevelState = Result;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(LevelTimer);
		LevelEndTime = World->GetTimeSeconds();
	}

	RestaurantDebug::Print(FString::Printf(TEXT("LEVEL %s! Rating %d"),
		Result == ERestaurantLevelState::Cleared ? TEXT("CLEARED") : TEXT("FAILED"), GetRating()), FColor::Magenta);
	OnLevelEnded.Broadcast(Result);
}
