#include "Interaction/FridgeDoorComponent.h"

#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "Interaction/NeilBurstComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantPointerComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/GlowGazeButtonComponent.h"
#include "Interaction/NeilItemVisuals.h"

#define LOCTEXT_NAMESPACE "FridgeDoor"

UFridgeDoorComponent::UFridgeDoorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // 被看著、開著、或正在開關的時候才 Tick

	InitBoxExtent(FVector(8.f, 60.f, 85.f));
	SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetCollisionResponseToAllChannels(ECR_Ignore);
	SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	SetGenerateOverlapEvents(false);
	SetHiddenInGame(true);
	ShapeColor = FColor(120, 220, 255);

	GazeText = LOCTEXT("Open", "打開冰箱");
}

void UFridgeDoorComponent::BeginPlay()
{
	Super::BeginPlay();

	ZoneCollision = GetCollisionEnabled();
	CollectParts();
	if (MistMaterial && MistCount > 0)
	{
		Mist = UNeilBurstComponent::Create(GetOwner(), MistMaterial, MistCount + 6);
	}
	SetInsideShown(false);
	ApplyDoorAngle(0.f);
	if (DemoInterval > 0.f)
	{
		SetComponentTickEnabled(true);
	}
}

void UFridgeDoorComponent::CollectParts()
{
	Doors.Reset();
	Inside.Reset();
	Lights.Reset();
	OpeningBox = FBox(ForceInit);

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	TArray<USceneComponent*> Components;
	Owner->GetComponents<USceneComponent>(Components);

	TSet<USceneComponent*> InsideSet;
	for (USceneComponent* Component : Components)
	{
		if (!Component || Component == this)
		{
			continue;
		}

		if (DoorTag != NAME_None && Component->ComponentHasTag(DoorTag))
		{
			FDoor Door;
			Door.Component = Component;
			Door.BaseLocation = Component->GetRelativeLocation();
			Door.BaseRotation = Component->GetRelativeRotation().Quaternion();

			// 轉軸：門在父元件座標裡的外側前緣（+X 是冰箱正面）
			FBox Box(ForceInit);
			const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Component);
			if (Mesh && Mesh->GetStaticMesh())
			{
				const FTransform Relative = Component->GetRelativeTransform();
				const FBox Local = Mesh->GetStaticMesh()->GetBoundingBox();
				FVector Corners[8];
				Local.GetVertices(Corners);
				for (const FVector& Corner : Corners)
				{
					Box += Relative.TransformPosition(Corner);
				}
			}
			else
			{
				Box += Door.BaseLocation;
			}
			OpeningBox += Box;
			Door.Sign = Door.BaseLocation.Y >= 0.f ? 1.f : -1.f;
			Door.Hinge = FVector(Box.Max.X, Door.Sign > 0.f ? Box.Max.Y : Box.Min.Y, Door.BaseLocation.Z);
			Doors.Add(Door);
			continue;
		}

		const bool bInside = (InsideTag != NAME_None && Component->ComponentHasTag(InsideTag)) || Component->IsA<UGlowGazeButtonComponent>();
		if (bInside)
		{
			InsideSet.Add(Component);
			TArray<USceneComponent*> Children;
			Component->GetChildrenComponents(/*bIncludeAllDescendants*/ true, Children);
			InsideSet.Append(Children);
		}
	}

	for (USceneComponent* Component : InsideSet)
	{
		if (ULightComponent* Light = Cast<ULightComponent>(Component))
		{
			Lights.Emplace(Light, Light->Intensity);
		}
		FInside Entry;
		Entry.Component = Component;
		if (const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
		{
			Entry.Collision = Primitive->GetCollisionEnabled();
		}
		Inside.Add(Entry);
	}
}

void UFridgeDoorComponent::SetInsideShown(bool bShown)
{
	bInsideShown = bShown;
	for (const FInside& Entry : Inside)
	{
		USceneComponent* Component = Entry.Component.Get();
		if (!Component)
		{
			continue;
		}
		Component->SetVisibility(bShown, /*bPropagateToChildren*/ false);
		if (UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Component))
		{
			Primitive->SetCollisionEnabled(bShown ? Entry.Collision : ECollisionEnabled::NoCollision);
		}
	}

	// 開著的時候門前這塊不能擋視線，不然看不到裡面的食材
	SetCollisionEnabled(bShown ? ECollisionEnabled::NoCollision : ZoneCollision);
}

void UFridgeDoorComponent::ApplyDoorAngle(float Angle)
{
	CurrentAngle = Angle;
	for (const FDoor& Door : Doors)
	{
		USceneComponent* Component = Door.Component.Get();
		if (!Component)
		{
			continue;
		}
		const FQuat Swing(FVector::UpVector, FMath::DegreesToRadians(Angle * Door.Sign));
		Component->SetRelativeLocationAndRotation(
			Door.Hinge + Swing.RotateVector(Door.BaseLocation - Door.Hinge),
			Swing * Door.BaseRotation);
	}
}

float UFridgeDoorComponent::EaseOpen(float T) const
{
	// back-out：衝過頭一點再回來
	const float C1 = Overshoot;
	const float C3 = C1 + 1.f;
	const float U = T - 1.f;
	return 1.f + C3 * U * U * U + C1 * U * U;
}

void UFridgeDoorComponent::Open(APawn* Viewer)
{
	if (Viewer)
	{
		LastViewer = Viewer;
		BindTrigger(Viewer);
	}
	IdleTime = 0.f;
	if (bWantOpen)
	{
		return;
	}

	bWantOpen = true;
	bMistDone = false;
	UNeilItemVisuals::PlaySound(this, OpenSound, GetComponentLocation());
	UNeilItemVisuals::Rumble(Viewer, 0.3f, 0.08f);
	SetComponentTickEnabled(true);
}

void UFridgeDoorComponent::Close()
{
	if (!bWantOpen)
	{
		return;
	}
	bWantOpen = false;
	IdleTime = 0.f;
	UNeilItemVisuals::PlaySound(this, CloseSound, GetComponentLocation());
	SetComponentTickEnabled(true);
}

bool UFridgeDoorComponent::IsViewerLookingAtFridge() const
{
	APawn* Pawn = LastViewer.Get();
	if (!Pawn)
	{
		const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		Pawn = PC ? PC->GetPawn() : nullptr;
	}
	if (!Pawn)
	{
		return false;
	}

	// 雷射指著冰箱的任何地方
	if (const URestaurantPointerComponent* Pointer = Pawn->FindComponentByClass<URestaurantPointerComponent>())
	{
		if (Pointer->GetHoveredActor() == GetOwner())
		{
			return true;
		}
	}

	// 頭大致朝著冰箱（VR 用相機管理員的位置，就是頭盔）
	FVector EyeLocation;
	FRotator EyeRotation;
	if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
	{
		PC->GetPlayerViewPoint(EyeLocation, EyeRotation);
	}
	else
	{
		Pawn->GetActorEyesViewPoint(EyeLocation, EyeRotation);
	}

	const FVector ToFridge = GetComponentLocation() - EyeLocation;
	const float Distance = ToFridge.Size();
	if (Distance > KeepOpenDistance)
	{
		return false;
	}
	if (Distance < KINDA_SMALL_NUMBER)
	{
		return true;
	}
	const float CosAngle = FVector::DotProduct(ToFridge / Distance, EyeRotation.Vector());
	return CosAngle >= FMath::Cos(FMath::DegreesToRadians(KeepOpenAngle));
}

void UFridgeDoorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 凝視進度 → 先開一條縫
	float TargetPeek = 0.f;
	if (bGazed && !bWantOpen)
	{
		if (const URestaurantGazeComponent* Gaze = ViewerGaze.Get(); Gaze && Gaze->GetGazeTarget() == this)
		{
			TargetPeek = Gaze->GetGazeProgress();
		}
	}
	PeekAlpha = FMath::FInterpTo(PeekAlpha, TargetPeek, DeltaTime, 18.f);

	if (DemoInterval > 0.f)
	{
		const float Before = DemoTime;
		DemoTime += DeltaTime;
		const float TakeAt = DemoInterval * 0.5f;
		if (bWantOpen && bInsideShown && Before < TakeAt && DemoTime >= TakeAt)
		{
			TArray<UGlowGazeButtonComponent*> Food;
			GetOwner()->GetComponents<UGlowGazeButtonComponent>(Food);
			if (Food.Num() > 0)
			{
				Food[DemoTakeIndex++ % Food.Num()]->PlayTakeAnimation(nullptr);
			}
		}
		if (DemoTime >= DemoInterval)
		{
			DemoTime = 0.f;
			bWantOpen ? Close() : Open(nullptr);
		}
	}

	if (bWantOpen)
	{
		OpenAlpha = FMath::Min(OpenAlpha + DeltaTime / OpenDuration, 1.f);

		IdleTime = IsViewerLookingAtFridge() ? 0.f : IdleTime + DeltaTime;
		if (IdleTime >= CloseDelay && DemoInterval <= 0.f)
		{
			Close();
		}
	}
	else
	{
		OpenAlpha = FMath::Max(OpenAlpha - DeltaTime / CloseDuration, 0.f);
	}

	const float DoorAlpha = bWantOpen ? EaseOpen(OpenAlpha) : FMath::SmoothStep(0.f, 1.f, OpenAlpha);
	ApplyDoorAngle(FMath::Max(OpenAngle * DoorAlpha, PeekAngle * PeekAlpha));

	// 門開過 HideInsideAngle 才讓裡面出現（不然暫代的層板會穿出關著的門）
	if (bWantOpen && !bInsideShown && CurrentAngle > HideInsideAngle)
	{
		SetInsideShown(true);

		// 食材一個接一個彈出來：上層先、從左到右
		TArray<UGlowGazeButtonComponent*> Food;
		for (const FInside& Entry : Inside)
		{
			if (UGlowGazeButtonComponent* Button = Cast<UGlowGazeButtonComponent>(Entry.Component.Get()))
			{
				Food.Add(Button);
			}
		}
		Food.Sort([](const UGlowGazeButtonComponent& A, const UGlowGazeButtonComponent& B)
		{
			const FVector LA = A.GetRelativeLocation();
			const FVector LB = B.GetRelativeLocation();
			return FMath::Abs(LA.Z - LB.Z) > 5.f ? LA.Z > LB.Z : LA.Y > LB.Y;
		});
		for (int32 i = 0; i < Food.Num(); ++i)
		{
			Food[i]->PlayPopIn(0.08f + i * PopInStagger);
		}
	}

	// 冷氣白霧：門一打開就噴出來
	if (bWantOpen && !bMistDone && CurrentAngle > 12.f)
	{
		bMistDone = true;
		EmitMist(MistCount, 1.f);
	}

	// 裡面的燈跟著門慢慢亮起來
	const float LightAlpha = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(CurrentAngle / FMath::Max(OpenAngle, 1.f), 0.f, 1.f));
	for (const TPair<TWeakObjectPtr<ULightComponent>, float>& Light : Lights)
	{
		if (ULightComponent* L = Light.Key.Get())
		{
			L->SetIntensity(Light.Value * LightAlpha);
		}
	}

	// 門快關好了才把裡面藏起來
	if (!bWantOpen && bInsideShown && CurrentAngle <= HideInsideAngle)
	{
		SetInsideShown(false);
		UNeilItemVisuals::Rumble(LastViewer.Get(), 0.15f, 0.05f);
		EmitMist(FMath::Max(MistCount / 3, 1), 0.5f); // 關門擠出一小團
	}

	if (!bWantOpen && !bGazed && OpenAlpha <= 0.f && PeekAlpha < 0.01f && DemoInterval <= 0.f)
	{
		PeekAlpha = 0.f;
		ApplyDoorAngle(0.f);
		SetComponentTickEnabled(false);
	}
}

void UFridgeDoorComponent::EmitMist(int32 Count, float Strength)
{
	if (!Mist || Count <= 0 || !OpeningBox.IsValid || Doors.Num() == 0)
	{
		return;
	}
	const USceneComponent* DoorParent = Doors[0].Component.IsValid() ? Doors[0].Component->GetAttachParent() : nullptr;
	const FTransform ParentToWorld = DoorParent ? DoorParent->GetComponentTransform() : GetOwner()->GetActorTransform();
	for (int32 i = 0; i < Count; ++i)
	{
		// 從門口（前緣）的隨機位置噴出：往前、往下沉（冷空氣比較重），左右散開
		const FVector Local(OpeningBox.Max.X - 2.f,
			FMath::FRandRange(OpeningBox.Min.Y + 8.f, OpeningBox.Max.Y - 8.f),
			FMath::FRandRange(OpeningBox.Min.Z + 8.f, OpeningBox.Max.Z - 10.f));
		const FVector LocalVel(FMath::FRandRange(35.f, 70.f) * Strength, FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-25.f, 5.f));
		Mist->Emit(ParentToWorld.TransformPosition(Local), ParentToWorld.TransformVectorNoScale(LocalVel),
			FMath::FRandRange(10.f, 16.f) * Strength, FMath::FRandRange(34.f, 48.f) * Strength,
			FMath::FRandRange(0.9f, 1.4f), 12.f, 1.6f, 0.9f);
	}
}

int32 UFridgeDoorComponent::GetMistCount() const
{
	return Mist ? Mist->GetLiveCount() : 0;
}

void UFridgeDoorComponent::BindTrigger(APawn* Pawn)
{
	if (!bTriggerTakesGazedFood || !Pawn || BoundInput.IsValid())
	{
		return;
	}
	// alex 的 RestaurantPlayerInput 建的 Enhanced Input 元件；同一個扳機動作，多綁一個「看著＋按扳機」
	static const TCHAR* ActionPath = TEXT("/Game/Core/Input/IA_Restaurant_Interact.IA_Restaurant_Interact");
	UInputAction* Action = LoadObject<UInputAction>(nullptr, ActionPath);
	if (!Action)
	{
		return;
	}
	TArray<UEnhancedInputComponent*> Inputs;
	Pawn->GetComponents<UEnhancedInputComponent>(Inputs);
	for (UEnhancedInputComponent* Input : Inputs)
	{
		const bool bHasInteract = Input->GetActionEventBindings().ContainsByPredicate(
			[Action](const TUniquePtr<FEnhancedInputActionEventBinding>& Binding) { return Binding && Binding->GetAction() == Action; });
		if (bHasInteract)
		{
			TriggerHandle = Input->BindAction(Action, ETriggerEvent::Started, this, &UFridgeDoorComponent::OnTriggerPressed).GetHandle();
			BoundInput = Input;
			return;
		}
	}
}

void UFridgeDoorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEnhancedInputComponent* Input = BoundInput.Get())
	{
		Input->RemoveBindingByHandle(TriggerHandle);
	}
	BoundInput = nullptr;
	Super::EndPlay(EndPlayReason);
}

void UFridgeDoorComponent::OnTriggerPressed()
{
	APawn* Pawn = BoundInput.IsValid() ? Cast<APawn>(BoundInput->GetOwner()) : nullptr;
	if (!Pawn)
	{
		return;
	}
	// 雷射已經指著能互動的東西：交給原本的扳機流程，不要重複
	if (const URestaurantPointerComponent* Pointer = Pawn->FindComponentByClass<URestaurantPointerComponent>())
	{
		if (Pointer->GetHoveredTarget())
		{
			return;
		}
	}
	if (const URestaurantGazeComponent* Gaze = Pawn->FindComponentByClass<URestaurantGazeComponent>())
	{
		TakeGazed(Pawn, Gaze->GetGazeTarget());
	}
}

bool UFridgeDoorComponent::TakeGazed(APawn* Pawn, UObject* Target)
{
	if (!Target)
	{
		return false;
	}
	if (Target == this)
	{
		if (bWantOpen)
		{
			return false;
		}
		if (Pawn)
		{
			if (URestaurantGazeComponent* Gaze = Pawn->FindComponentByClass<URestaurantGazeComponent>())
			{
				Gaze->MarkTriggered(this);
			}
		}
		Open(Pawn);
		return true;
	}
	UGlowGazeButtonComponent* Button = Cast<UGlowGazeButtonComponent>(Target);
	if (!Button || Button->GetOwner() != GetOwner() || !bInsideShown || !Button->IsCollisionEnabled())
	{
		return false;
	}
	if (!IRestaurantInteractable::Execute_CanInteract(Button, Pawn, ERestaurantItem::None))
	{
		return false;
	}
	// 走跟雷射＋扳機一樣的路（會標記這次凝視已觸發，不會再拿一次）
	IRestaurantInteractable::Execute_Interact(Button, Pawn, ERestaurantItem::None);
	IdleTime = 0.f;
	return true;
}

bool UFridgeDoorComponent::CanGaze_Implementation(APawn* Viewer) const
{
	return !bWantOpen;
}

float UFridgeDoorComponent::GetGazeDwellTime_Implementation() const
{
	return DwellTime;
}

FText UFridgeDoorComponent::GetGazeText_Implementation(APawn* Viewer) const
{
	return GazeText;
}

void UFridgeDoorComponent::OnGazeBegin_Implementation(APawn* Viewer)
{
	bGazed = true;
	ViewerGaze = Viewer ? Viewer->FindComponentByClass<URestaurantGazeComponent>() : nullptr;
	BindTrigger(Viewer);
	SetComponentTickEnabled(true);
}

void UFridgeDoorComponent::OnGazeEnd_Implementation(APawn* Viewer)
{
	bGazed = false;
	ViewerGaze = nullptr;
}

void UFridgeDoorComponent::OnGazeTriggered_Implementation(APawn* Viewer)
{
	Open(Viewer);
}

FText UFridgeDoorComponent::GetInteractionText_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const
{
	return GazeText;
}

bool UFridgeDoorComponent::CanInteract_Implementation(APawn* Instigator, ERestaurantItem HeldItem) const
{
	return !bWantOpen;
}

ERestaurantItem UFridgeDoorComponent::Interact_Implementation(APawn* Instigator, ERestaurantItem HeldItem)
{
	Open(Instigator);
	return HeldItem;
}

#undef LOCTEXT_NAMESPACE
