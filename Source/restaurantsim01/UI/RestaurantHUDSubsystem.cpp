#include "UI/RestaurantHUDSubsystem.h"

#include "UI/PauseMenuActor.h"
#include "UI/PointerHintActor.h"
#include "UI/StartMenuActor.h"
#include "UI/ResultsActor.h"
#include "UI/RestaurantHUDActor.h"
#include "UI/RecipeBoardActor.h"
#include "UI/RecipeViewActor.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"

bool URestaurantHUDSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URestaurantHUDSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!InWorld.GetAuthGameMode<ARestaurantGameMode>())
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("HUD: %s is not using ARestaurantGameMode, HUD not spawned"), *InWorld.GetMapName());
		return;
	}

	if (InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient; // 不會被存進地圖

	HUDActor = InWorld.SpawnActor<ARestaurantHUDActor>(ARestaurantHUDActor::StaticClass(), FTransform::Identity, Params);
	UE_LOG(LogRestaurantUI, Log, TEXT("HUD: spawned %s in %s"), HUDActor ? *HUDActor->GetName() : TEXT("(failed)"), *InWorld.GetMapName());

	PauseMenu = InWorld.SpawnActor<ARestaurantPauseMenuActor>(ARestaurantPauseMenuActor::StaticClass(), FTransform::Identity, Params);
	UE_LOG(LogRestaurantUI, Log, TEXT("HUD: spawned %s"), PauseMenu ? *PauseMenu->GetName() : TEXT("pause menu (failed)"));

	Results = InWorld.SpawnActor<ARestaurantResultsActor>(ARestaurantResultsActor::StaticClass(), FTransform::Identity, Params);
	UE_LOG(LogRestaurantUI, Log, TEXT("HUD: spawned %s"), Results ? *Results->GetName() : TEXT("results screen (failed)"));

	StartMenu = InWorld.SpawnActor<ARestaurantStartMenuActor>(ARestaurantStartMenuActor::StaticClass(), FTransform::Identity, Params);
	UE_LOG(LogRestaurantUI, Log, TEXT("HUD: spawned %s"), StartMenu ? *StartMenu->GetName() : TEXT("start menu (failed)"));

	PointerHint = InWorld.SpawnActor<ARestaurantPointerHintActor>(ARestaurantPointerHintActor::StaticClass(), FTransform::Identity, Params);
	UE_LOG(LogRestaurantUI, Log, TEXT("HUD: spawned %s"), PointerHint ? *PointerHint->GetName() : TEXT("pointer hint (failed)"));

	RecipeView = InWorld.SpawnActor<ARestaurantRecipeViewActor>(ARestaurantRecipeViewActor::StaticClass(), FTransform::Identity, Params);
	UE_LOG(LogRestaurantUI, Log, TEXT("HUD: spawned %s"), RecipeView ? *RecipeView->GetName() : TEXT("recipe view (failed)"));

	// 配方圖：地圖裡已經放了就不再生成
	for (TActorIterator<ARestaurantRecipeBoardActor> It(&InWorld); It; ++It)
	{
		RecipeBoard = *It;
		break;
	}
	if (RecipeBoard)
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("HUD: using placed %s"), *RecipeBoard->GetName());
	}
	else if (InWorld.GetMapName().EndsWith(ARestaurantRecipeBoardActor::DefaultMapName))
	{
		RecipeBoard = InWorld.SpawnActor<ARestaurantRecipeBoardActor>(ARestaurantRecipeBoardActor::StaticClass(),
			ARestaurantRecipeBoardActor::GetDefaultTransform(), Params);
		UE_LOG(LogRestaurantUI, Log, TEXT("HUD: spawned %s"), RecipeBoard ? *RecipeBoard->GetName() : TEXT("recipe board (failed)"));
	}
}
