#include "Interaction/NeilBurstComponent.h"

#include "Components/MaterialBillboardComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName GlowParam(TEXT("Glow"));
}

UNeilBurstComponent::UNeilBurstComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // 有粒子在飛才 Tick
}

UNeilBurstComponent* UNeilBurstComponent::Create(AActor* Owner, UMaterialInterface* Material, int32 PoolSize, FName Name)
{
	if (!Owner || !Material || PoolSize <= 0)
	{
		return nullptr;
	}
	UNeilBurstComponent* Fx = NewObject<UNeilBurstComponent>(Owner, Name);
	if (USceneComponent* Root = Owner->GetRootComponent())
	{
		Fx->SetupAttachment(Root);
	}
	Fx->RegisterComponent();

	for (int32 i = 0; i < PoolSize; ++i)
	{
		UMaterialBillboardComponent* Sprite = NewObject<UMaterialBillboardComponent>(Owner);
		Sprite->SetupAttachment(Fx);
		Sprite->SetUsingAbsoluteLocation(true);
		Sprite->SetUsingAbsoluteScale(true);
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Material, Fx);
		MID->SetScalarParameterValue(GlowParam, 0.f);
		Sprite->AddElement(MID, nullptr, false, 1.f, 1.f, nullptr);
		Sprite->SetVisibility(false);
		Sprite->RegisterComponent();
		Fx->Sprites.Add(Sprite);
		Fx->SpriteMIDs.Add(MID);
	}
	Fx->Particles.SetNum(PoolSize);
	return Fx;
}

void UNeilBurstComponent::Emit(const FVector& WorldLocation, const FVector& Velocity, float StartSize, float EndSize, float Life,
	float Gravity, float Drag, float Glow)
{
	if (Particles.Num() == 0 || Life <= 0.f)
	{
		return;
	}
	// 輪流用；全部都在飛的話蓋掉最舊的
	const int32 Index = NextIndex;
	NextIndex = (NextIndex + 1) % Particles.Num();

	FParticle& P = Particles[Index];
	P.Pos = WorldLocation;
	P.Vel = Velocity;
	P.Age = 0.f;
	P.Life = Life;
	P.StartSize = StartSize;
	P.EndSize = EndSize;
	P.Gravity = Gravity;
	P.Drag = Drag;
	P.Glow = Glow;
	SetComponentTickEnabled(true);
}

void UNeilBurstComponent::SetColor(const FLinearColor& Color)
{
	for (UMaterialInstanceDynamic* MID : SpriteMIDs)
	{
		if (MID)
		{
			MID->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}

int32 UNeilBurstComponent::GetLiveCount() const
{
	int32 Count = 0;
	for (const FParticle& P : Particles)
	{
		Count += P.Life > 0.f ? 1 : 0;
	}
	return Count;
}

void UNeilBurstComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	bool bAnyAlive = false;
	for (int32 i = 0; i < Particles.Num() && i < Sprites.Num(); ++i)
	{
		FParticle& P = Particles[i];
		UMaterialBillboardComponent* Sprite = Sprites[i];
		if (!Sprite)
		{
			continue;
		}
		if (P.Life <= 0.f)
		{
			if (Sprite->IsVisible())
			{
				Sprite->SetVisibility(false);
			}
			continue;
		}

		P.Age += DeltaTime;
		const float A = P.Age / P.Life;
		if (A >= 1.f)
		{
			P.Life = -1.f;
			Sprite->SetVisibility(false);
			continue;
		}
		bAnyAlive = true;

		P.Vel.Z -= P.Gravity * DeltaTime;
		P.Vel *= FMath::Max(0.f, 1.f - P.Drag * DeltaTime);
		P.Pos += P.Vel * DeltaTime;

		// 大小：一開始長得快、後面慢；亮度：很快亮起來、慢慢淡掉
		const float Grow = 1.f - FMath::Square(1.f - A);
		const float Size = FMath::Lerp(P.StartSize, P.EndSize, Grow);
		const float Fade = FMath::Min(A / 0.12f, 1.f) * (1.f - A);

		Sprite->SetWorldLocation(P.Pos);
		if (Sprite->Elements.Num() > 0)
		{
			Sprite->Elements[0].BaseSizeX = Size;
			Sprite->Elements[0].BaseSizeY = Size;
			Sprite->MarkRenderStateDirty();
		}
		if (UMaterialInstanceDynamic* MID = SpriteMIDs.IsValidIndex(i) ? SpriteMIDs[i].Get() : nullptr)
		{
			MID->SetScalarParameterValue(GlowParam, P.Glow * Fade);
		}
		if (!Sprite->IsVisible())
		{
			Sprite->SetVisibility(true);
		}
	}

	if (!bAnyAlive)
	{
		SetComponentTickEnabled(false);
	}
}
