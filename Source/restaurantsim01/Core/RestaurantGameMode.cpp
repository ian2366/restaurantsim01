#include "Core/RestaurantGameMode.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void ARestaurantGameMode::BeginPlay()
{
	Super::BeginPlay();
	Rating = InitialRating;
	bGameOver = false;
	OnRatingChanged.Broadcast(Rating, 0);
}

void ARestaurantGameMode::ReportCustomerServed()
{
	AddRating(ServedBonus);
}

void ARestaurantGameMode::ReportCustomerFailed()
{
	AddRating(-FailedPenalty);
}

void ARestaurantGameMode::AddRating(int32 Delta)
{
	if (bGameOver || Delta == 0)
	{
		return;
	}

	const int32 Old = Rating;
	Rating = FMath::Max(0, Rating + Delta);
	if (MaxRating > 0)
	{
		Rating = FMath::Min(Rating, MaxRating);
	}

	if (Rating != Old)
	{
		OnRatingChanged.Broadcast(Rating, Rating - Old);
	}

	if (Rating <= 0)
	{
		bGameOver = true;
		HandleGameOver();
		OnGameOver.Broadcast();
	}
}

void ARestaurantGameMode::HandleGameOver_Implementation()
{
}

bool ARestaurantGameMode::SetRestaurantPaused(bool bPaused)
{
	if (bPaused && bGameOver)
	{
		return false;
	}
	if (bPaused == IsRestaurantPaused())
	{
		return true;
	}
	if (!UGameplayStatics::SetGamePaused(this, bPaused))
	{
		return false;
	}
	UE_LOG(LogTemp, Log, TEXT("Restaurant: %s"), bPaused ? TEXT("paused") : TEXT("resumed"));
	OnPauseChanged.Broadcast(bPaused);
	return true;
}

void ARestaurantGameMode::TogglePause()
{
	SetRestaurantPaused(!IsRestaurantPaused());
}

bool ARestaurantGameMode::IsRestaurantPaused() const
{
	return UGameplayStatics::IsGamePaused(this);
}

ARestaurantGameMode* ARestaurantGameMode::GetRestaurantGameMode(const UObject* WorldContextObject)
{
	return Cast<ARestaurantGameMode>(UGameplayStatics::GetGameMode(WorldContextObject));
}
