#include "Interaction/GlowGazeButtonComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Interaction/DispenseFeedbackComponent.h"
#include "Interaction/ItemFlyout.h"
#include "Interaction/NeilItemVisuals.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/RestaurantHUDActor.h"

UGlowGazeButtonComponent::UGlowGazeButtonComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // 只有被看著或正在「彈」的時候才 Tick
}

void UGlowGazeButtonComponent::BeginPlay()
{
	Super::BeginPlay();

	BaseScale = GetRelativeScale3D();

	// 底下所有模型的材質都換成動態材質，之後才能改 Glow
	TArray<USceneComponent*> Children;
	GetChildrenComponents(/*bIncludeAllDescendants*/ true, Children);
	for (USceneComponent* Child : Children)
	{
		UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Child);
		if (!Mesh)
		{
			continue;
		}
		for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
		{
			if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(Index))
			{
				GlowMaterials.Add(MID);
			}
		}
	}
}

void UGlowGazeButtonComponent::OnGazeBegin_Implementation(APawn* Viewer)
{
	Super::OnGazeBegin_Implementation(Viewer);

	bGazed = true;
	ViewerGaze = Viewer ? Viewer->FindComponentByClass<URestaurantGazeComponent>() : nullptr;
	SetComponentTickEnabled(true);
}

void UGlowGazeButtonComponent::OnGazeEnd_Implementation(APawn* Viewer)
{
	Super::OnGazeEnd_Implementation(Viewer);

	bGazed = false;
	ViewerGaze = nullptr;
	// 繼續 Tick，等「彈一下」結束後再恢復原狀並停止
}

void UGlowGazeButtonComponent::OnGazeTriggered_Implementation(APawn* Viewer)
{
	// alex 的版本會呼叫 AddItem，但不會把「有沒有放進去」傳出來（例如物品欄滿了就放不進去）。
	// 所以前後各記一次物品欄，比較這樣東西有沒有真的多一個，不靠 IsFull() 猜。
	URestaurantInventoryComponent* Inventory = Viewer ? Viewer->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
	const TArray<ERestaurantItem> SlotsBefore = Inventory ? Inventory->GetSlots() : TArray<ERestaurantItem>();

	Super::OnGazeTriggered_Implementation(Viewer);

	if (GiveItem != ERestaurantItem::None)
	{
		const auto CountGiven = [this](const TArray<ERestaurantItem>& Slots)
		{
			return Slots.FilterByPredicate([this](ERestaurantItem Item) { return Item == GiveItem; }).Num();
		};
		const bool bGiven = Inventory && CountGiven(Inventory->GetSlots()) > CountGiven(SlotsBefore);
		if (!bGiven)
		{
			// 沒拿到：不演「拿到了」（不出東西、不飛、不亮），改成按鈕左右抖一下＋輕輕震一下
			if (DenyTimeLeft <= 0.f)
			{
				DenyBaseLocation = GetRelativeLocation();
			}
			DenyTimeLeft = DenyDuration;
			UNeilItemVisuals::Rumble(Viewer, 0.15f, 0.06f);
			SetComponentTickEnabled(true);
			return;
		}
	}

	// 拿到東西的動畫：Actor 上有 Dispense Feedback 就交給它演（咖啡要先倒），沒有就直接從按鈕飛出去
	if (GiveItem != ERestaurantItem::None)
	{
		UDispenseFeedbackComponent* Dispenser = GetOwner() ? GetOwner()->FindComponentByClass<UDispenseFeedbackComponent>() : nullptr;
		// kuoyc 的物品欄：那一格等飛入動畫到了才換、彈一下（咖啡要先倒，等久一點）
		ARestaurantHUDActor::ExpectItemFlyout(this, GiveItem, Dispenser ? 8.f : 4.f);
		if (Dispenser)
		{
			Dispenser->Dispense(GiveItem, Viewer, this);
		}
		else
		{
			AItemFlyout::Spawn(this, GiveItem, GetComponentLocation() + GetOwner()->GetActorForwardVector() * 8.f, Viewer);
			UNeilItemVisuals::Rumble(Viewer, 0.4f, 0.1f);
		}
	}

	PulseTimeLeft = PulseDuration;
	SetComponentTickEnabled(true);
}

void UGlowGazeButtonComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// 凝視進度（0～1）：只有玩家的目標真的是這個按鈕時才算
	float Progress = 0.f;
	if (bGazed)
	{
		if (const URestaurantGazeComponent* Gaze = ViewerGaze.Get(); Gaze && Gaze->GetGazeTarget() == this)
		{
			Progress = Gaze->GetGazeProgress();
		}
	}

	float Glow = Progress * MaxGlow;
	float ScaleMultiplier = bGazed ? HoverScale : 1.f;

	if (PulseTimeLeft > 0.f)
	{
		PulseTimeLeft = FMath::Max(PulseTimeLeft - DeltaTime, 0.f);
		const float Alpha = PulseTimeLeft / PulseDuration; // 1 → 0
		Glow = FMath::Max(Glow, PulseGlow * Alpha);
		ScaleMultiplier *= FMath::Lerp(1.f, PulseScale, Alpha);
	}

	ApplyFeedback(Glow, ScaleMultiplier);

	// 「拿不到」：沿按鈕的左右方向抖，越抖越小，結束時回到原位
	if (DenyTimeLeft > 0.f)
	{
		DenyTimeLeft = FMath::Max(DenyTimeLeft - DeltaTime, 0.f);
		const float Elapsed = DenyDuration - DenyTimeLeft;
		const float Offset = DenyTimeLeft > 0.f
			? DenyShakeDistance * FMath::Sin(Elapsed * 2.f * PI * 12.f) * (DenyTimeLeft / DenyDuration)
			: 0.f;
		SetRelativeLocation(DenyBaseLocation + GetRelativeRotation().RotateVector(FVector::RightVector) * Offset);
	}

	if (!bGazed && PulseTimeLeft <= 0.f && DenyTimeLeft <= 0.f)
	{
		ApplyFeedback(0.f, 1.f);
		SetComponentTickEnabled(false);
	}
}

void UGlowGazeButtonComponent::ApplyFeedback(float Glow, float ScaleMultiplier)
{
	CurrentGlow = Glow;
	for (UMaterialInstanceDynamic* MID : GlowMaterials)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(GlowParameterName, Glow);
		}
	}
	SetRelativeScale3D(BaseScale * ScaleMultiplier);
}
