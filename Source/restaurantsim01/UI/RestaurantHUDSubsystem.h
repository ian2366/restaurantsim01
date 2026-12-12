// kuoyc：遊戲開始時自動生成 VR HUD（ARestaurantHUDActor）、暫停選單、結算畫面、開始選單、光線互動提示、配方畫面，
// 不用改 Pawn、GameMode 或地圖。
//
// 只在遊戲世界（PIE、打包後的遊戲）而且 GameMode 是 ARestaurantGameMode 時才生成；
// 編輯器視窗、其他 GameMode 的地圖都不會出現。

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RestaurantHUDSubsystem.generated.h"

class ARestaurantHUDActor;
class ARestaurantPauseMenuActor;
class ARestaurantResultsActor;
class ARestaurantStartMenuActor;
class ARestaurantPointerHintActor;
class ARestaurantRecipeBoardActor;
class ARestaurantRecipeViewActor;

UCLASS()
class RESTAURANTSIM01_API URestaurantHUDSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	ARestaurantHUDActor* GetHUDActor() const { return HUDActor; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|HUD")
	ARestaurantPauseMenuActor* GetPauseMenu() const { return PauseMenu; }
	ARestaurantResultsActor* GetResults() const { return Results; }
	ARestaurantStartMenuActor* GetStartMenu() const { return StartMenu; }
	ARestaurantPointerHintActor* GetPointerHint() const { return PointerHint; }
	ARestaurantRecipeBoardActor* GetRecipeBoard() const { return RecipeBoard; }
	ARestaurantRecipeViewActor* GetRecipeView() const { return RecipeView; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ARestaurantHUDActor> HUDActor;

	UPROPERTY(Transient)
	TObjectPtr<ARestaurantPauseMenuActor> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<ARestaurantResultsActor> Results;

	UPROPERTY(Transient)
	TObjectPtr<ARestaurantStartMenuActor> StartMenu;

	UPROPERTY(Transient)
	TObjectPtr<ARestaurantPointerHintActor> PointerHint;

	/** 牆上的配方圖：地圖裡有放就用那個，沒有的話在 L_Restaurant 自動生成 */
	UPROPERTY(Transient)
	TObjectPtr<ARestaurantRecipeBoardActor> RecipeBoard;

	/** 看配方鍵叫出來的配方畫面（#31） */
	UPROPERTY(Transient)
	TObjectPtr<ARestaurantRecipeViewActor> RecipeView;
};
