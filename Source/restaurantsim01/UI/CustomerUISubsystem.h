// kuoyc：幫每位客人（ian 的 ACustomer）在執行時加上 UCustomerUIComponent（完整點單、血條）。
//
// - 不改 BP_Customer、CustomerSpawner：監聽世界的「Actor 生成」事件，生成的是 ACustomer 就加元件；
//   開始時已經在場上的客人也會補上。
// - 只在遊戲世界（PIE、打包後的遊戲）而且 GameMode 是 ARestaurantGameMode 時作用，跟 URestaurantHUDSubsystem 一樣。

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CustomerUISubsystem.generated.h"

class ACustomer;
class UCustomerUIComponent;

UCLASS()
class RESTAURANTSIM01_API UCustomerUISubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** 幫一位客人加上 UI 元件（已經有的話直接回傳） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|CustomerUI")
	UCustomerUIComponent* AttachUI(ACustomer* Customer);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void HandleActorSpawned(AActor* Actor);

	FDelegateHandle SpawnHandle;
	int32 AttachedCount = 0;
};
