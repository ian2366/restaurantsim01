#include "Core/RestaurantGameMode.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

void ARestaurantGameMode::BeginPlay()
{
	Super::BeginPlay();
	Rating = InitialRating;
	bGameOver = false;
	bRecipeVisible = false;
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
		SetRecipeVisible(false);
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
	if (bPaused)
	{
		SetRecipeVisible(false); // 暫停選單跟配方畫面不要疊在一起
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

bool ARestaurantGameMode::SetRecipeVisible(bool bVisible)
{
	if (bVisible && (bGameOver || IsRestaurantPaused()))
	{
		return false;
	}
	if (bVisible == bRecipeVisible)
	{
		return true;
	}
	bRecipeVisible = bVisible;
	UE_LOG(LogTemp, Log, TEXT("Restaurant: recipe %s"), bVisible ? TEXT("shown") : TEXT("hidden"));
	OnRecipeVisibilityChanged.Broadcast(bVisible);
	return true;
}

void ARestaurantGameMode::ToggleRecipe()
{
	SetRecipeVisible(!bRecipeVisible);
}

ARestaurantGameMode* ARestaurantGameMode::GetRestaurantGameMode(const UObject* WorldContextObject)
{
	return Cast<ARestaurantGameMode>(UGameplayStatics::GetGameMode(WorldContextObject));
}
