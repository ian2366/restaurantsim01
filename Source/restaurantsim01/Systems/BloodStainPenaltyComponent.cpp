#include "Systems/BloodStainPenaltyComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"
#include "Systems/RestaurantLevelSubsystem.h"
#include "Interaction/BloodStain.h"

UBloodStainPenaltyComponent::UBloodStainPenaltyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UBloodStainPenaltyComponent* UBloodStainPenaltyComponent::AttachTo(AActor* Stain, float Delay, int32 Penalty)
{
	if (!IsValid(Stain) || Delay <= 0.f || Penalty <= 0)
	{
		return nullptr;
	}
	UBloodStainPenaltyComponent* Component = NewObject<UBloodStainPenaltyComponent>(Stain, TEXT("BloodStainPenalty"));
	Component->RegisterComponent();
	Component->Start(Delay, Penalty);
	if (ABloodStain* NeilStain = Cast<ABloodStain>(Stain))
	{
		NeilStain->OnCleaned.AddDynamic(Component, &UBloodStainPenaltyComponent::HandleStainCleaned);
	}
	return Component;
}

void UBloodStainPenaltyComponent::Start(float Delay, int32 InPenalty)
{
	Penalty = InPenalty;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(PenaltyTimer, this, &UBloodStainPenaltyComponent::OnPenaltyTimer, Delay, false);
	}
}

float UBloodStainPenaltyComponent::GetRemainingTime() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(World->GetTimerManager().GetTimerRemaining(PenaltyTimer), 0.f) : 0.f;
}

void UBloodStainPenaltyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 血漬被清掉（Destroy）：取消計時，不扣分
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PenaltyTimer);
	}
	Super::EndPlay(EndPlayReason);
}

void UBloodStainPenaltyComponent::HandleStainCleaned(ABloodStain* Stain)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PenaltyTimer);
	}
}

void UBloodStainPenaltyComponent::OnPenaltyTimer()
{
	if (bPenalized)
	{
		return;
	}
	bPenalized = true; // 每灘只扣一次
	if (URestaurantLevelSubsystem* Level = GetWorld() ? GetWorld()->GetSubsystem<URestaurantLevelSubsystem>() : nullptr)
	{
		Level->ReportBloodStainNotCleaned(Penalty);
	}
}
