#include "Core/RestaurantGazeComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantGazeTarget.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	bool IsGazeTarget(const UObject* Object)
	{
		return Object && Object->GetClass()->ImplementsInterface(URestaurantGazeTarget::StaticClass());
	}
}

URestaurantGazeComponent::URestaurantGazeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	PrimaryComponentTick.bTickEvenWhenPaused = true; // 暫停選單也要能用凝視選
}

void URestaurantGazeComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	Camera = Owner ? Owner->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera)
	{
		UE_LOG(LogTemp, Warning, TEXT("RestaurantGaze: %s has no camera, gaze disabled"), Owner ? *Owner->GetName() : TEXT("?"));
		SetComponentTickEnabled(false);
		return;
	}

	// 準心：引擎內建的球（直徑 100），掛在相機前方
	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		Reticle = NewObject<UStaticMeshComponent>(Owner, TEXT("RestaurantGazeReticle"));
		Reticle->SetStaticMesh(Sphere);
		Reticle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Reticle->SetCastShadow(false);
		Reticle->SetupAttachment(Camera);
		Reticle->RegisterComponent();
		ReticleMaterial = Reticle->CreateAndSetMaterialInstanceDynamic(0);
		UpdateReticle();
	}
}

void URestaurantGazeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetTarget(nullptr);
	if (Reticle)
	{
		Reticle->DestroyComponent();
		Reticle = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool URestaurantGazeComponent::IsLocallyControlled() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled() && Pawn->IsPlayerControlled();
}

AActor* URestaurantGazeComponent::GetGazeTargetActor() const
{
	UObject* Target = CurrentTarget.Get();
	if (AActor* Actor = Cast<AActor>(Target))
	{
		return Actor;
	}
	if (const UActorComponent* Component = Cast<UActorComponent>(Target))
	{
		return Component->GetOwner();
	}
	return nullptr;
}

float URestaurantGazeComponent::GetCurrentDwellTime() const
{
	UObject* Target = CurrentTarget.Get();
	const float Custom = Target ? IRestaurantGazeTarget::Execute_GetGazeDwellTime(Target) : -1.f;
	return Custom > 0.f ? Custom : DefaultDwellTime;
}

float URestaurantGazeComponent::GetGazeProgress() const
{
	if (!CurrentTarget.IsValid())
	{
		return 0.f;
	}
	if (bTriggered)
	{
		return 1.f;
	}
	return FMath::Clamp(Elapsed / FMath::Max(GetCurrentDwellTime(), KINDA_SMALL_NUMBER), 0.f, 1.f);
}

FText URestaurantGazeComponent::GetGazeText() const
{
	UObject* Target = CurrentTarget.Get();
	return Target ? IRestaurantGazeTarget::Execute_GetGazeText(Target, Cast<APawn>(GetOwner())) : FText::GetEmpty();
}

UObject* URestaurantGazeComponent::FindGazeTarget(const FHitResult& Hit) const
{
	AActor* HitActor = Hit.GetActor();

	// 先找打到的元件（和它在同一個 Actor 裡的父元件），例如冰箱上的某一個拿取鍵
	for (USceneComponent* Component = Hit.GetComponent(); Component; Component = Component->GetAttachParent())
	{
		if (Component->GetOwner() != HitActor)
		{
			break;
		}
		if (IsGazeTarget(Component))
		{
			return Component;
		}
	}

	// 再找 Actor 和它的 Attach Parent，例如客人
	for (AActor* Actor = HitActor; Actor; Actor = Actor->GetAttachParentActor())
	{
		if (IsGazeTarget(Actor))
		{
			return Actor;
		}
	}
	return nullptr;
}

void URestaurantGazeComponent::MarkTriggered(UObject* Target)
{
	if (Target && CurrentTarget.Get() == Target)
	{
		bTriggered = true;
	}
}

void URestaurantGazeComponent::SetTarget(UObject* NewTarget)
{
	UObject* OldTarget = CurrentTarget.Get();
	if (OldTarget == NewTarget)
	{
		return;
	}

	APawn* Viewer = Cast<APawn>(GetOwner());
	if (OldTarget)
	{
		IRestaurantGazeTarget::Execute_OnGazeEnd(OldTarget, Viewer);
	}

	CurrentTarget = NewTarget;
	Elapsed = 0.f;
	bTriggered = false;

	if (NewTarget)
	{
		IRestaurantGazeTarget::Execute_OnGazeBegin(NewTarget, Viewer);
	}
	OnGazeTargetChanged.Broadcast(NewTarget);
}

void URestaurantGazeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Camera || !IsLocallyControlled())
	{
		SetTarget(nullptr);
		if (Reticle)
		{
			Reticle->SetVisibility(false);
		}
		return;
	}

	APawn* Viewer = Cast<APawn>(GetOwner());
	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + Camera->GetForwardVector() * MaxDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantGaze), /*bTraceComplex*/ false, GetOwner());
	FHitResult Hit;
	UObject* NewTarget = nullptr;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, TraceChannel, Params))
	{
		UObject* Found = FindGazeTarget(Hit);
		// 暫停中只能凝視暫停選單（Actor 有勾 Tick Even When Paused），冰箱、客人等都不會觸發
		if (Found && GetWorld()->IsPaused())
		{
			const AActor* FoundActor = Cast<AActor>(Found);
			if (!FoundActor)
			{
				if (const UActorComponent* FoundComponent = Cast<UActorComponent>(Found))
				{
					FoundActor = FoundComponent->GetOwner();
				}
			}
			if (!FoundActor || !FoundActor->PrimaryActorTick.bTickEvenWhenPaused)
			{
				Found = nullptr;
			}
		}
		if (Found && IRestaurantGazeTarget::Execute_CanGaze(Found, Viewer))
		{
			NewTarget = Found;
		}
	}
	SetTarget(NewTarget);

	if (UObject* Target = CurrentTarget.Get(); Target && !bTriggered)
	{
		Elapsed += DeltaTime;
		if (Elapsed >= GetCurrentDwellTime())
		{
			bTriggered = true;
			UE_LOG(LogTemp, Log, TEXT("RestaurantGaze: triggered %s"), *GetNameSafe(Target));
			IRestaurantGazeTarget::Execute_OnGazeTriggered(Target, Viewer);
			OnGazeTriggered.Broadcast(Target);
		}
	}

	UpdateReticle();
}

void URestaurantGazeComponent::UpdateReticle()
{
	if (!Reticle)
	{
		return;
	}
	Reticle->SetVisibility(bShowReticle);
	if (!bShowReticle)
	{
		return;
	}

	const float Progress = GetGazeProgress();
	const float Size = FMath::Lerp(ReticleIdleSize, ReticleFullSize, Progress);
	Reticle->SetRelativeLocation(FVector(ReticleDistance, 0.f, 0.f));
	Reticle->SetRelativeScale3D(FVector(Size / 100.f));

	if (ReticleMaterial)
	{
		// 白 → 綠；看滿是亮綠。引擎內建形狀的材質有 Color 參數
		const FLinearColor Idle(0.9f, 0.9f, 0.9f);
		const FLinearColor Full(0.1f, 1.f, 0.2f);
		ReticleMaterial->SetVectorParameterValue(TEXT("Color"),
			CurrentTarget.IsValid() ? FLinearColor::LerpUsingHSV(Idle, Full, Progress) : Idle);
	}
}
