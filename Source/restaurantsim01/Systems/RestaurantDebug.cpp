#include "Systems/RestaurantDebug.h"

#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarRestaurantDebug(
	TEXT("restaurant.Debug"),
	1,
	TEXT("1 = show restaurant debug messages on screen, 0 = log only"));

void RestaurantDebug::Print(const FString& Message, const FColor& Color)
{
	UE_LOG(LogTemp, Log, TEXT("[Restaurant] %s"), *Message);

	if (GEngine && CVarRestaurantDebug.GetValueOnGameThread() != 0)
	{
		GEngine->AddOnScreenDebugMessage(-1, 8.f, Color, Message);
	}
}
