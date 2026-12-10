#include "Interaction/NeilItemVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

namespace
{
	FString MeshPath(const FString& Name)
	{
		return FString::Printf(TEXT("/Game/Art/Props/%s.%s"), *Name, *Name);
	}

	UStaticMesh* FindMesh(ERestaurantItem Item)
	{
		if (Item == ERestaurantItem::None)
		{
			return nullptr;
		}
		// 洗過的菜：用菜的模型（rayyo 洗過的菜上的水珠像蟲），外觀差別交給 CreateItemOverlay
		const ERestaurantItem MeshItem = Item == ERestaurantItem::WashedVegetable ? ERestaurantItem::Vegetable : Item;
		const FString Key = StaticEnum<ERestaurantItem>()->GetNameStringByValue(static_cast<int64>(MeshItem));

		TArray<FString> Candidates;
		if (Item == ERestaurantItem::Coffee)
		{
			Candidates.Add(TEXT("SM_CoffeeCup"));
		}
		else if (Item == ERestaurantItem::CleaningTool)
		{
			Candidates.Add(TEXT("SM_Mop"));
		}
		Candidates.Add(TEXT("SM_Ing_") + Key);
		Candidates.Add(TEXT("SM_") + Key);

		for (const FString& Name : Candidates)
		{
			const FString Path = MeshPath(Name);
			// 先確認資源存在，避免 LoadObject 對不存在的路徑噴警告
			if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Path)))
			{
				if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path))
				{
					return Mesh;
				}
			}
		}
		return nullptr;
	}
}

UStaticMesh* UNeilItemVisuals::GetItemMesh(ERestaurantItem Item)
{
	static TMap<ERestaurantItem, TWeakObjectPtr<UStaticMesh>> Cache;
	if (const TWeakObjectPtr<UStaticMesh>* Found = Cache.Find(Item))
	{
		if (Found->IsValid())
		{
			return Found->Get();
		}
	}
	UStaticMesh* Mesh = FindMesh(Item);
	Cache.Add(Item, Mesh);
	return Mesh;
}

float UNeilItemVisuals::GetFitScale(const UStaticMesh* Mesh, float MaxSize)
{
	if (!Mesh)
	{
		return 1.f;
	}
	const FVector Size = Mesh->GetBoundingBox().GetSize();
	const float Longest = Size.GetMax();
	return Longest > KINDA_SMALL_NUMBER ? MaxSize / Longest : 1.f;
}

UMaterialInterface* UNeilItemVisuals::CreateItemOverlay(ERestaurantItem Item, UObject* Outer)
{
	if (Item != ERestaurantItem::WashedVegetable)
	{
		return nullptr;
	}
	static const TCHAR* OverlayPath = TEXT("/Game/Environment/Materials/M_Neil_WashOverlay.M_Neil_WashOverlay");
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, OverlayPath);
	if (!Base)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer ? Outer : GetTransientPackage());
	MID->SetScalarParameterValue(TEXT("Dirt"), 0.f);
	MID->SetScalarParameterValue(TEXT("Wet"), 0.5f);
	MID->SetScalarParameterValue(TEXT("Fresh"), 1.f);
	return MID;
}

bool UNeilItemVisuals::ApplyItemMesh(UStaticMeshComponent* Component, ERestaurantItem Item, float MaxSize)
{
	if (!Component)
	{
		return false;
	}
	UStaticMesh* Mesh = GetItemMesh(Item);
	Component->SetStaticMesh(Mesh);
	Component->SetVisibility(Mesh != nullptr, true);
	if (!Mesh)
	{
		return false;
	}
	Component->SetRelativeScale3D(FVector(GetFitScale(Mesh, MaxSize)));
	Component->SetOverlayMaterial(CreateItemOverlay(Item, Component));
	return true;
}

void UNeilItemVisuals::Rumble(APawn* Pawn, float Strength, float Duration)
{
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || Strength <= 0.f || Duration <= 0.f)
	{
		return;
	}
	PC->PlayDynamicForceFeedback(Strength, Duration, true, true, true, true);
	PC->SetHapticsByValue(0.5f, Strength, EControllerHand::Left);
	PC->SetHapticsByValue(0.5f, Strength, EControllerHand::Right);

	FTimerHandle Handle;
	TWeakObjectPtr<APlayerController> WeakPC(PC);
	PC->GetWorldTimerManager().SetTimer(Handle, [WeakPC]()
	{
		if (APlayerController* P = WeakPC.Get())
		{
			P->SetHapticsByValue(0.f, 0.f, EControllerHand::Left);
			P->SetHapticsByValue(0.f, 0.f, EControllerHand::Right);
		}
	}, Duration, false);
}

void UNeilItemVisuals::PlaySound(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float PitchJitter)
{
	if (!Sound || !WorldContext)
	{
		return;
	}
	const float Pitch = 1.f + FMath::FRandRange(-PitchJitter, PitchJitter);
	const float Volume = FMath::FRandRange(0.9f, 1.f);
	UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume, Pitch);
}
