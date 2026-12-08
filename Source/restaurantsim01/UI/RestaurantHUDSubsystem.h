// kuoyc：遊戲開始時自動生成 VR HUD（ARestaurantHUDActor）和暫停選單（ARestaurantPauseMenuActor），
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

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ARestaurantHUDActor> HUDActor;

	UPROPERTY(Transient)
	TObjectPtr<ARestaurantPauseMenuActor> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<ARestaurantResultsActor> Results;
};
