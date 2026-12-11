#include "Core/RestaurantPlayerInputComponent.h"

#include "Core/RestaurantDesktopModeComponent.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantPointerComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"

URestaurantPlayerInputComponent::URestaurantPlayerInputComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// 預設按鍵：Vive 手把 + 鍵盤（沒有頭盔時測試用）
	// Vive 手把沒有 A/X 鍵，換物品欄改用觸控板按下
	InteractKeys = { FKey(TEXT("Vive_Right_Trigger_Click")), EKeys::E };
	NextSlotKeys = { FKey(TEXT("Vive_Right_Trackpad_Click")), EKeys::Tab };
	PreviousSlotKeys = { FKey(TEXT("Vive_Left_Trackpad_Click")), EKeys::Q };
	MenuKeys = { FKey(TEXT("Vive_Left_Menu_Click")), EKeys::M };
	RecipeKeys = { FKey(TEXT("Vive_Right_Menu_Click")), EKeys::R }; // #31：右手選單鍵看配方
}

void URestaurantPlayerInputComponent::BeginPlay()
{
	Super::BeginPlay();

	auto MakeAction = [this](const TCHAR* Name)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name);
		Action->ValueType = EInputActionValueType::Boolean;
		return Action;
	};
	InteractAction = MakeAction(TEXT("IA_Restaurant_Interact"));
	NextSlotAction = MakeAction(TEXT("IA_Restaurant_NextSlot"));
	PreviousSlotAction = MakeAction(TEXT("IA_Restaurant_PreviousSlot"));
	MenuAction = MakeAction(TEXT("IA_Restaurant_Menu"));
	RecipeAction = MakeAction(TEXT("IA_Restaurant_Recipe")); // 暫停中不觸發：暫停時配方畫面打不開
	MenuAction->bTriggerWhenPaused = true; // 暫停中也要能按選單鍵繼續
	InteractAction->bTriggerWhenPaused = true; // 暫停選單的按鈕也能扳機選（光線暫停中只認暫停選單，見 URestaurantPointerComponent）

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Restaurant"));
	for (const FKey& Key : InteractKeys)      { MappingContext->MapKey(InteractAction, Key); }
	for (const FKey& Key : NextSlotKeys)      { MappingContext->MapKey(NextSlotAction, Key); }
	for (const FKey& Key : PreviousSlotKeys)  { MappingContext->MapKey(PreviousSlotAction, Key); }
	for (const FKey& Key : MenuKeys)          { MappingContext->MapKey(MenuAction, Key); }
	for (const FKey& Key : RecipeKeys)        { MappingContext->MapKey(RecipeAction, Key); }

	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &URestaurantPlayerInputComponent::HandleControllerChanged);
		Setup(Cast<APlayerController>(Pawn->GetController()));
	}

	// 沒有頭盔：自動加上電腦測試模式（有頭盔時完全不會加）
	if (bEnableDesktopMode && !URestaurantDesktopModeComponent::IsVRActive()
		&& GetOwner() && !GetOwner()->FindComponentByClass<URestaurantDesktopModeComponent>())
	{
		URestaurantDesktopModeComponent* DesktopMode = NewObject<URestaurantDesktopModeComponent>(GetOwner(), TEXT("RestaurantDesktopMode"));
		DesktopMode->RegisterComponent();
	}

	// 凝視（PLAN 6.2）：藍圖沒有掛的話自動加一個，用預設值（停留 1 秒）
	if (GetOwner() && !GetOwner()->FindComponentByClass<URestaurantGazeComponent>())
	{
		URestaurantGazeComponent* Gaze = NewObject<URestaurantGazeComponent>(GetOwner(), TEXT("RestaurantGaze"));
		Gaze->RegisterComponent();
	}
}

void URestaurantPlayerInputComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Teardown();
	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		Pawn->ReceiveControllerChangedDelegate.RemoveDynamic(this, &URestaurantPlayerInputComponent::HandleControllerChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void URestaurantPlayerInputComponent::HandleControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	Teardown();
	Setup(Cast<APlayerController>(NewController));
}

void URestaurantPlayerInputComponent::Setup(APlayerController* PC)
{
	if (!PC || !PC->IsLocalController() || BoundController.IsValid())
	{
		return;
	}

	if (ULocalPlayer* LP = PC->GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			Subsystem->AddMappingContext(MappingContext, MappingPriority);
		}
	}

	InputComp = NewObject<UEnhancedInputComponent>(GetOwner(), TEXT("RestaurantInput"));
	InputComp->RegisterComponent();
	InputComp->BindAction(InteractAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnInteract);
	InputComp->BindAction(NextSlotAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnNextSlot);
	InputComp->BindAction(PreviousSlotAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnPreviousSlot);
	InputComp->BindAction(MenuAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnMenu);
	InputComp->BindAction(RecipeAction, ETriggerEvent::Started, this, &URestaurantPlayerInputComponent::OnRecipe);
	PC->PushInputComponent(InputComp);

	BoundController = PC;
}

void URestaurantPlayerInputComponent::Teardown()
{
	if (APlayerController* PC = BoundController.Get())
	{
		if (InputComp)
		{
			PC->PopInputComponent(InputComp);
		}
		if (ULocalPlayer* LP = PC->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
			{
				Subsystem->RemoveMappingContext(MappingContext);
			}
		}
	}
	if (InputComp)
	{
		InputComp->DestroyComponent();
		InputComp = nullptr;
	}
	BoundController.Reset();
}

URestaurantInventoryComponent* URestaurantPlayerInputComponent::GetInventory() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
}

URestaurantPointerComponent* URestaurantPlayerInputComponent::GetPointer() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<URestaurantPointerComponent>() : nullptr;
}

bool URestaurantPlayerInputComponent::Interact()
{
	URestaurantPointerComponent* Pointer = GetPointer();
	URestaurantInventoryComponent* Inventory = GetInventory();
	if (!Pointer || !Inventory)
	{
		return false;
	}

	const int32 Slot = Inventory->GetSelectedSlot();
	const ERestaurantItem Held = Inventory->GetItemAt(Slot);
	bool bInteracted = false;
	const ERestaurantItem Result = Pointer->TryInteract(Cast<APawn>(GetOwner()), Held, bInteracted);
	if (bInteracted && Result != Held)
	{
		Inventory->SetItemAt(Slot, Result);
	}
	return bInteracted;
}

void URestaurantPlayerInputComponent::OnInteract(const FInputActionValue& Value)
{
	Interact();
}

void URestaurantPlayerInputComponent::OnNextSlot(const FInputActionValue& Value)
{
	if (URestaurantInventoryComponent* Inventory = GetInventory())
	{
		Inventory->SelectNextSlot();
	}
}

void URestaurantPlayerInputComponent::OnMenu(const FInputActionValue& Value)
{
	if (ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this))
	{
		GameMode->TogglePause();
	}
}

void URestaurantPlayerInputComponent::OnRecipe(const FInputActionValue& Value)
{
	if (ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this))
	{
		GameMode->ToggleRecipe();
	}
}

void URestaurantPlayerInputComponent::OnPreviousSlot(const FInputActionValue& Value)
{
	if (URestaurantInventoryComponent* Inventory = GetInventory())
	{
		Inventory->SelectPreviousSlot();
	}
}
