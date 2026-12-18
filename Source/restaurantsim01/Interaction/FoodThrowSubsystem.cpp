#include "Interaction/FoodThrowSubsystem.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantDesktopModeComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantHeldItemComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantPointerComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Interaction/FoodThrowConfig.h"
#include "Interaction/FoodThrowPrompt.h"
#include "Interaction/FoodThrowRules.h"
#include "Interaction/FoodSplatTextures.h"
#include "Interaction/ThrownFood.h"
#include "Systems/Customer.h"

const TCHAR* UFoodThrowSubsystem::ThrowActionPath = TEXT("/Game/Core/Input/IA_Restaurant_Throw.IA_Restaurant_Throw");
const FKey UFoodThrowSubsystem::DesktopKey = EKeys::F;

const TArray<FKey>& UFoodThrowSubsystem::GetVRTriggerKeys()
{
	static const TArray<FKey> Keys = { EKeys::Vive_Left_Trigger_Click, EKeys::ValveIndex_Left_Trigger_Click, EKeys::OculusTouch_Left_Trigger_Click };
	return Keys;
}

bool UFoodThrowSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

void UFoodThrowSubsystem::Deinitialize()
{
	if (UEnhancedInputComponent* Input = BoundInput.Get())
	{
		Input->RemoveBindingByHandle(TriggerHandle);
	}
	BoundInput = nullptr;
	Super::Deinitialize();
}

void UFoodThrowSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	FFoodSplatTextures::Warm(); // 臉上痕跡的圖先畫好，第一次砸中時才不會先印出黑框
}

void UFoodThrowSubsystem::Tick(float DeltaTime)
{
	CooldownLeft = FMath::Max(CooldownLeft - DeltaTime, 0.f);
	TickDemo(DeltaTime);

	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	RebindTimer = FMath::Max(RebindTimer - DeltaTime, 0.f);
	if ((!BoundInput.IsValid() || BoundInput->GetOwner() != Pawn) && RebindTimer <= 0.f)
	{
		BindTrigger(Pawn);
		if (!BoundInput.IsValid())
		{
			RebindTimer = 2.f;
		}
	}
	// 跟 alex 的電腦模式（WASD、1～5）同樣直接讀鍵盤
	if (UsesDesktopKey(BoundInput.IsValid(), URestaurantDesktopModeComponent::IsVRActive()) && PC->WasInputKeyJustPressed(DesktopKey))
	{
		TryThrow(Pawn);
	}
	// 戴頭盔、alex 的按鍵還沒加：直接讀左扳機（模板的 IMC_Weapon_Left 讓 OpenXR 會送這幾個鍵）
	if (UsesVRTriggerKeys(BoundInput.IsValid(), URestaurantDesktopModeComponent::IsVRActive()))
	{
		for (const FKey& Key : GetVRTriggerKeys())
		{
			if (PC->WasInputKeyJustPressed(Key))
			{
				TryThrow(Pawn);
				break;
			}
		}
	}
	UpdatePrompt(Pawn);
}

TStatId UFoodThrowSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UFoodThrowSubsystem, STATGROUP_Tickables);
}

ACustomer* UFoodThrowSubsystem::GetThrowTarget(APawn* Pawn) const
{
	if (!Pawn)
	{
		return nullptr;
	}
	const URestaurantPointerComponent* Pointer = Pawn->FindComponentByClass<URestaurantPointerComponent>();
	const URestaurantGazeComponent* Gaze = Pawn->FindComponentByClass<URestaurantGazeComponent>();
	ACustomer* Aimed = FindAimedCustomer(Pawn);
	return GetThrowTargetFrom(Pawn,
		Aimed ? Aimed : (Pointer ? Pointer->GetHoveredTarget() : nullptr),
		Gaze ? Gaze->GetGazeTargetActor() : nullptr,
		GetViewerLocation(Pawn));
}

ACustomer* UFoodThrowSubsystem::GetThrowTargetFrom(APawn* Pawn, UObject* PointerHovered, AActor* GazeActor, const FVector& ViewerLoc) const
{
	const URestaurantInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
	if (!Inventory || CooldownLeft > 0.f || !FFoodThrowRules::IsThrowable(Inventory->GetSelectedItem()))
	{
		return nullptr;
	}
	ACustomer* Target = FFoodThrowRules::ResolveTarget(PointerHovered, GazeActor);
	if (!Target)
	{
		return nullptr;
	}
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	if (FFoodThrowRules::IsBlockedByAssembly(GetWorld(), ViewerLoc, Config->AssemblyFrontDepth, Config->AssemblySideMargin))
	{
		return nullptr;
	}
	return Target;
}

bool UFoodThrowSubsystem::TryThrow(APawn* Pawn)
{
	ACustomer* Target = GetThrowTarget(Pawn);
	return Target && ThrowAt(Pawn, Target);
}

AThrownFood* UFoodThrowSubsystem::ThrowAt(APawn* Pawn, ACustomer* Target)
{
	URestaurantInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
	if (!Inventory || !IsValid(Target) || CooldownLeft > 0.f)
	{
		return nullptr;
	}
	const ERestaurantItem Item = Inventory->GetSelectedItem();
	if (!FFoodThrowRules::IsThrowable(Item))
	{
		return nullptr;
	}

	// 從手上的模型出發；沒有（或藏起來）就從眼前 30 cm
	FTransform Start(GetViewerLocation(Pawn) + Pawn->GetActorForwardVector() * 30.f);
	if (const URestaurantHeldItemComponent* Held = Pawn->FindComponentByClass<URestaurantHeldItemComponent>())
	{
		if (const UStaticMeshComponent* HeldMesh = Held->GetHeldMesh(); HeldMesh && HeldMesh->GetVisibleFlag())
		{
			Start = HeldMesh->GetComponentTransform();
		}
	}

	const FFoodThrowHitRule Rule = UFoodThrowConfig::Get()->GetHitRule(Item);
	if (!Rule.bUnlimited)
	{
		// 先扣別格的同種食材，手上（選中的格子）留著，才能連續丟；丟到最後一個才扣選中的那格
		const TArray<ERestaurantItem> Slots = Inventory->GetSlots();
		const int32 Selected = Inventory->GetSelectedSlot();
		int32 RemoveAt = Selected;
		for (int32 i = Slots.Num() - 1; i >= 0; --i)
		{
			if (i != Selected && Slots[i] == Item)
			{
				RemoveAt = i;
				break;
			}
		}
		if (!Inventory->SetItemAt(RemoveAt, ERestaurantItem::None))
		{
			return nullptr;
		}
	}
	CooldownLeft = Rule.Cooldown;
	return AThrownFood::Launch(GetWorld(), Item, Start, Target, Pawn, true);
}

namespace
{
	FVector DemoStart(const ACustomer* Target)
	{
		return AThrownFood::GetFacePoint(Target) + Target->GetActorForwardVector() * 250.f - FVector(0.f, 0.f, 20.f);
	}
}

AThrownFood* UFoodThrowSubsystem::DemoThrow(ERestaurantItem Item, ACustomer* Target)
{
	if (!FFoodThrowRules::IsThrowable(Item) || !IsValid(Target) || Target->IsDead())
	{
		return nullptr;
	}
	return AThrownFood::Launch(GetWorld(), Item, FTransform(DemoStart(Target)), Target, nullptr, false);
}

void UFoodThrowSubsystem::TickDemo(float DeltaTime)
{
	const float Interval = UFoodThrowConfig::Get()->DemoInterval;
	if (Interval <= 0.f)
	{
		return;
	}
	ACustomer* Target = nullptr;
	for (TActorIterator<ACustomer> It(GetWorld()); It; ++It)
	{
		if (IsValid(*It) && !It->IsDead())
		{
			Target = *It;
			break;
		}
	}
	if (!Target)
	{
		return;
	}
	// 前半段顯示提示（讓截圖看得到），時間到就丟
	DemoTimer += DeltaTime;
	if (DemoTimer >= Interval)
	{
		DemoTimer = 0.f;
		if (Prompt)
		{
			Prompt->HideNow();
		}
		static const ERestaurantItem Items[] = { ERestaurantItem::Egg, ERestaurantItem::Rice, ERestaurantItem::Meat, ERestaurantItem::Sauce, ERestaurantItem::Coffee };
		DemoThrow(Items[DemoIndex++ % UE_ARRAY_COUNT(Items)], Target);
	}
	else if (DemoTimer >= Interval * 0.5f)
	{
		if (AFoodThrowPrompt* P = GetPrompt())
		{
			P->ShowFor(Target, DemoStart(Target), true, false);
		}
	}
}

FVector UFoodThrowSubsystem::GetViewerLocation(const APawn* Pawn)
{
	if (!Pawn)
	{
		return FVector::ZeroVector;
	}
	if (const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>())
	{
		return Camera->GetComponentLocation();
	}
	return Pawn->GetPawnViewLocation();
}

ACustomer* UFoodThrowSubsystem::FindAimedCustomer(const APawn* Pawn) const
{
	if (!Pawn)
	{
		return nullptr;
	}
	// ian 的客人只有入座等餐時才給凝視、alex 的雷射只認可以互動的東西；砸食材自己瞄，走路、排隊的客人也丟得到
	FVector Start;
	FVector Dir;
	if (const URestaurantPointerComponent* Pointer = Pawn->FindComponentByClass<URestaurantPointerComponent>())
	{
		Start = Pointer->GetComponentLocation();
		Dir = Pointer->GetForwardVector();
	}
	else if (const UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>())
	{
		Start = Camera->GetComponentLocation();
		Dir = Camera->GetForwardVector();
	}
	else
	{
		return nullptr;
	}
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	return FFoodThrowRules::FindAimedCustomer(GetWorld(), Start, Dir, Config->AimRange, Config->AimRadius, Pawn);
}

void UFoodThrowSubsystem::BindTrigger(APawn* Pawn)
{
	if (UEnhancedInputComponent* Old = BoundInput.Get())
	{
		Old->RemoveBindingByHandle(TriggerHandle);
	}
	BoundInput = nullptr;

	// 左扳機：alex 的 IA_Restaurant_Throw（#63）。綁在 alex 的 RestaurantPlayerInput 建的 Enhanced Input 元件上
	// （認法跟冰箱一樣：有綁互動鍵的那個），不碰互動鍵本身
	UInputAction* Throw = LoadObject<UInputAction>(nullptr, ThrowActionPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	const UInputAction* Interact = LoadObject<UInputAction>(nullptr, TEXT("/Game/Core/Input/IA_Restaurant_Interact.IA_Restaurant_Interact"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Throw || !Interact || !Pawn)
	{
		return;
	}
	TArray<UEnhancedInputComponent*> Inputs;
	Pawn->GetComponents<UEnhancedInputComponent>(Inputs);
	for (UEnhancedInputComponent* Input : Inputs)
	{
		const bool bIsPlayerInput = Input->GetActionEventBindings().ContainsByPredicate(
			[Interact](const TUniquePtr<FEnhancedInputActionEventBinding>& Binding) { return Binding && Binding->GetAction() == Interact; });
		if (bIsPlayerInput)
		{
			TriggerHandle = Input->BindAction(Throw, ETriggerEvent::Started, this, &UFoodThrowSubsystem::OnTriggerPressed).GetHandle();
			BoundInput = Input;
			return;
		}
	}
}

void UFoodThrowSubsystem::OnTriggerPressed()
{
	TryThrow(BoundInput.IsValid() ? Cast<APawn>(BoundInput->GetOwner()) : nullptr);
}

void UFoodThrowSubsystem::UpdatePrompt(APawn* Pawn)
{
	const bool bVR = URestaurantDesktopModeComponent::IsVRActive();
	if (!CanPromptThrow(BoundInput.IsValid(), bVR))
	{
		// 按了沒反應的時候不要叫玩家按（現在電腦有 F、頭盔有左扳機，所以其實都會顯示）
		if (Prompt)
		{
			Prompt->HideNow();
		}
		return;
	}
	const URestaurantPointerComponent* Pointer = Pawn->FindComponentByClass<URestaurantPointerComponent>();
	const URestaurantGazeComponent* Gaze = Pawn->FindComponentByClass<URestaurantGazeComponent>();
	ACustomer* Aimed = FindAimedCustomer(Pawn);
	UpdatePromptFrom(Pawn,
		Aimed ? Aimed : (Pointer ? Pointer->GetHoveredTarget() : nullptr),
		Gaze ? Gaze->GetGazeTargetActor() : nullptr,
		GetViewerLocation(Pawn),
		bVR);
}

void UFoodThrowSubsystem::UpdatePromptFrom(APawn* Pawn, UObject* PointerHovered, AActor* GazeActor, const FVector& ViewerLoc, bool bVR)
{
	if (ACustomer* Target = GetThrowTargetFrom(Pawn, PointerHovered, GazeActor, ViewerLoc))
	{
		if (AFoodThrowPrompt* P = GetPrompt())
		{
			const URestaurantInventoryComponent* Inventory = Pawn->FindComponentByClass<URestaurantInventoryComponent>();
			const FFoodThrowStyle* Style = Inventory ? UFoodThrowConfig::Get()->FindStyle(Inventory->GetSelectedItem()) : nullptr;
			P->ShowFor(Target, ViewerLoc, bVR, Style && Style->bSplash);
		}
	}
	else if (Prompt)
	{
		Prompt->HideNow();
	}
}

AFoodThrowPrompt* UFoodThrowSubsystem::GetPrompt()
{
	if (!Prompt && GetWorld())
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Prompt = GetWorld()->SpawnActor<AFoodThrowPrompt>(AFoodThrowPrompt::StaticClass(), FTransform::Identity, Params);
	}
	return Prompt;
}
