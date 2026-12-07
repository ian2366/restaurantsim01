#include "Core/RestaurantGazeTarget.h"

bool IRestaurantGazeTarget::CanGaze_Implementation(APawn* Viewer) const
{
	return true;
}

float IRestaurantGazeTarget::GetGazeDwellTime_Implementation() const
{
	return -1.f;
}

FText IRestaurantGazeTarget::GetGazeText_Implementation(APawn* Viewer) const
{
	return FText::GetEmpty();
}

void IRestaurantGazeTarget::OnGazeBegin_Implementation(APawn* Viewer)
{
}

void IRestaurantGazeTarget::OnGazeEnd_Implementation(APawn* Viewer)
{
}

void IRestaurantGazeTarget::OnGazeTriggered_Implementation(APawn* Viewer)
{
}
