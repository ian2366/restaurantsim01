#include "UI/CustomerUISubsystem.h"

#include "UI/CustomerUIComponent.h"
#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"
#include "Systems/Customer.h"

#include "Engine/World.h"
#include "EngineUtils.h"

bool UCustomerUISubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UCustomerUISubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!InWorld.GetAuthGameMode<ARestaurantGameMode>() || InWorld.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &UCustomerUISubsystem::HandleActorSpawned));

	for (TActorIterator<ACustomer> It(&InWorld); It; ++It)
	{
		AttachUI(*It);
	}
	UE_LOG(LogRestaurantUI, Log, TEXT("CustomerUI: watching for customers in %s"), *InWorld.GetMapName());
}

void UCustomerUISubsystem::Deinitialize()
{
	if (SpawnHandle.IsValid())
	{
		if (UWorld* World = GetWorld())
		{
			World->RemoveOnActorSpawnedHandler(SpawnHandle);
		}
		SpawnHandle.Reset();
	}
	Super::Deinitialize();
}

void UCustomerUISubsystem::HandleActorSpawned(AActor* Actor)
{
	if (ACustomer* Customer = Cast<ACustomer>(Actor))
	{
		AttachUI(Customer);
	}
}

UCustomerUIComponent* UCustomerUISubsystem::AttachUI(ACustomer* Customer)
{
	if (!IsValid(Customer))
	{
		return nullptr;
	}
	if (UCustomerUIComponent* Existing = Customer->FindComponentByClass<UCustomerUIComponent>())
	{
		return Existing;
	}

	UCustomerUIComponent* UI = NewObject<UCustomerUIComponent>(Customer, TEXT("KuoycCustomerUI"), RF_Transient);
	UI->RegisterComponent(); // 客人已經 BeginPlay 的話，這裡會馬上呼叫元件的 BeginPlay
	Customer->AddInstanceComponent(UI);

	++AttachedCount;
	UE_LOG(LogRestaurantUI, Log, TEXT("CustomerUI: attached to %s (%d so far)"), *Customer->GetName(), AttachedCount);
	return UI;
}
