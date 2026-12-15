#include "Interaction/GlowGazeButtonComponent.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantGazeComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Interaction/DispenseFeedbackComponent.h"
#include "Interaction/ItemFlyout.h"
#include "Interaction/NeilBurstComponent.h"
#include "Interaction/NeilItemVisuals.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/RestaurantHUDActor.h"

namespace
{
	/** back-out：衝過頭一點再回來 */
	float GrabEaseOutBack(float T, float Overshoot = 1.7f)
	{
		const float U = T - 1.f;
		return 1.f + (Overshoot + 1.f) * U * U * U + Overshoot * U * U;
	}
}

UGlowGazeButtonComponent::UGlowGazeButtonComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // 只有被看著、正在「彈」或浮動的時候才 Tick
}

void UGlowGazeButtonComponent::BeginPlay()
{
	Super::BeginPlay();

	BaseScale = GetRelativeScale3D();
	BobPhase = static_cast<float>(GetTypeHash(GetName()) % 1000) / 1000.f * 2.f * PI;

	TArray<USceneComponent*> Children;
	GetChildrenComponents(/*bIncludeAllDescendants*/ true, Children);

	// 底下所有模型的材質都換成動態材質，之後才能改 Glow
	for (USceneComponent* Child : Children)
	{
		UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Child);
		if (!Mesh)
		{
			continue;
		}
		if (!ItemMesh.IsValid())
		{
			ItemMesh = Mesh;
			ItemBase = Mesh->GetRelativeTransform();
			ItemRadius = FMath::Max(Mesh->Bounds.SphereRadius, 3.f);
		}
		for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
		{
			if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(Index))
			{
				GlowMaterials.Add(MID);
			}
		}
	}

	// 食材的發光外框（疊在原本的材質上，不影響 rayyo 的顏色）
	if (HighlightOverlay && ItemMesh.IsValid())
	{
		HighlightMID = UMaterialInstanceDynamic::Create(HighlightOverlay, this);
		HighlightMID->SetScalarParameterValue(GlowParameterName, 0.f);
		ItemMesh->SetOverlayMaterial(HighlightMID);
	}

	// 進度光圈：面向鏡頭的圖片，平常藏著
	if (ProgressRingMaterial && GetOwner())
	{
		Ring = NewObject<UMaterialBillboardComponent>(GetOwner());
		Ring->SetupAttachment(this);
		Ring->SetUsingAbsoluteLocation(true);
		Ring->SetUsingAbsoluteScale(true);
		RingMID = UMaterialInstanceDynamic::Create(ProgressRingMaterial, this);
		RingMID->SetScalarParameterValue(TEXT("Glow"), 0.f);
		RingMID->SetScalarParameterValue(TEXT("Progress"), 0.f);
		Ring->AddElement(RingMID, nullptr, false, 1.f, 1.f, nullptr);
		Ring->SetVisibility(false);
		Ring->RegisterComponent();
	}

	if (SparkleMaterial && SparkleCount > 0)
	{
		Sparkles = UNeilBurstComponent::Create(GetOwner(), SparkleMaterial, SparkleCount);
	}

	if (IdleBob > 0.f && GetVisibleFlag())
	{
		SetComponentTickEnabled(true);
	}
}

void UGlowGazeButtonComponent::OnVisibilityChanged()
{
	Super::OnVisibilityChanged();
	// 注意：凝視按鈕本身是 Hidden In Game（看不到的盒子），IsVisible() 在遊戲裡永遠是 false，所以這裡都看 GetVisibleFlag()
	if (!GetVisibleFlag() && Ring)
	{
		Ring->SetVisibility(false);
	}
	if (GetVisibleFlag() && IdleBob > 0.f && HasBegunPlay())
	{
		SetComponentTickEnabled(true);
	}
}

void UGlowGazeButtonComponent::PlayPopIn(float Delay)
{
	if (!bRefillOnTake)
	{
		return;
	}
	// 借用補貨的流程：先藏著，Delay 秒後彈出來
	RefillTime = RefillDelay - FMath::Max(Delay, 0.f);
	ItemPop = 0.f;
	UpdateItemTransform();
	SetComponentTickEnabled(true);
}

void UGlowGazeButtonComponent::PlayTakeAnimation(APawn* Viewer)
{
	if (bRefillOnTake && ItemMesh.IsValid())
	{
		StartGrab(Viewer);
		PulseTimeLeft = PulseDuration;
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

	if (GiveItem != ERestaurantItem::None)
	{
		if (bRefillOnTake && ItemMesh.IsValid())
		{
			// 冰箱裡的食材：自己演「拿起來」，浮完再飛
			ARestaurantHUDActor::ExpectItemFlyout(this, GiveItem, 4.f);
			StartGrab(Viewer);
		}
		else
		{
			// 拿到東西的動畫：Actor 上有 Dispense Feedback 就交給它演（咖啡要先倒），沒有就直接從按鈕飛出去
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
	}

	PulseTimeLeft = PulseDuration;
	SetComponentTickEnabled(true);
}

FVector UGlowGazeButtonComponent::GetViewerEye(const APawn* Pawn) const
{
	if (!Pawn)
	{
		// 沒有玩家（測試）：當作玩家站在 Actor 正前方
		return GetComponentLocation() + (GetOwner() ? GetOwner()->GetActorForwardVector() : FVector::ForwardVector) * 100.f + FVector(0.f, 0.f, 40.f);
	}
	FVector Eye;
	FRotator Rot;
	if (const APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
	{
		PC->GetPlayerViewPoint(Eye, Rot);
	}
	else
	{
		Pawn->GetActorEyesViewPoint(Eye, Rot);
	}
	return Eye;
}

void UGlowGazeButtonComponent::StartGrab(APawn* Viewer)
{
	if (GrabTime >= 0.f)
	{
		FinishGrab(); // 上一個還在浮：直接讓它飛走
	}
	RefillTime = -1.f; // 正在補貨的話，新的那個馬上出現並被拿起來
	ItemPop = 1.f;

	UStaticMeshComponent* Mesh = ItemMesh.Get();
	const FVector From = Mesh ? Mesh->Bounds.Origin : GetComponentLocation();
	FVector ToViewer = GetViewerEye(Viewer) - From;
	ToViewer.Z = 0.f;
	ToViewer = ToViewer.GetSafeNormal();

	GrabViewer = Viewer;
	GrabWorldOffset = FVector(0.f, 0.f, GrabLiftHeight) + ToViewer * GrabTowardViewer;
	GrabTime = 0.f;
	GrabAlpha = 0.f;
	UNeilItemVisuals::Rumble(Viewer, 0.2f, 0.05f);
	SetComponentTickEnabled(true);
}

void UGlowGazeButtonComponent::FinishGrab()
{
	APawn* Viewer = GrabViewer.Get();
	UStaticMeshComponent* Mesh = ItemMesh.Get();
	const FVector At = Mesh ? Mesh->Bounds.Origin : GetComponentLocation();
	const float ItemSize = ItemRadius * 2.f;

	AItemFlyout::Spawn(this, GiveItem, At, Viewer);
	UNeilItemVisuals::Rumble(Viewer, 0.4f, 0.1f);

	// 光圈爆開
	RingBurstTime = 0.f;
	// 星星往四周噴
	if (Sparkles)
	{
		for (int32 i = 0; i < SparkleCount; ++i)
		{
			const float Angle = (i + FMath::FRand() * 0.6f) / SparkleCount * 2.f * PI;
			const FVector Dir = FVector(0.f, FMath::Cos(Angle), FMath::Sin(Angle));
			const FVector Side = GetOwner() ? GetOwner()->GetActorRotation().RotateVector(Dir) : Dir;
			const FVector Vel = Side * FMath::FRandRange(70.f, 120.f) + FVector(0.f, 0.f, 30.f);
			Sparkles->Emit(At + Side * ItemSize * 0.3f, Vel, FMath::FRandRange(5.f, 8.f), 1.5f, FMath::FRandRange(0.4f, 0.6f), 160.f, 3.f, 2.f);
		}
	}

	GrabTime = -1.f;
	GrabAlpha = 0.f;
	GrabViewer = nullptr;
	// 架上的這個已經飛走了，藏起來等補貨
	RefillTime = 0.f;
	ItemPop = 0.f;
	PulseTimeLeft = 0.f;
	UpdateItemTransform();
	SetComponentTickEnabled(true);
}

void UGlowGazeButtonComponent::UpdateItemTransform()
{
	UStaticMeshComponent* Mesh = ItemMesh.Get();
	if (!Mesh || (!bRefillOnTake && IdleBob <= 0.f))
	{
		return;
	}
	const float Bob = IdleBob > 0.f ? FMath::Sin(BobTime * 2.f * PI * IdleBobSpeed + BobPhase) : 0.f;
	FVector Loc = ItemBase.GetLocation() + FVector(0.f, 0.f, IdleBob * Bob);
	FQuat Rot = ItemBase.GetRotation();
	FVector Scale = ItemBase.GetScale3D() * FMath::Max(ItemPop, 0.001f);
	// 浮動時輕輕左右轉
	Rot = FQuat(FVector::UpVector, FMath::DegreesToRadians(5.f * Bob)) * Rot;

	if (GrabAlpha != 0.f)
	{
		// 世界座標的位移換成按鈕座標（按鈕本身可能被放大）
		Loc += GetComponentTransform().InverseTransformVector(GrabWorldOffset * GrabAlpha);
		Scale *= FMath::Lerp(1.f, GrabScale, GrabAlpha);
		Rot = FQuat(FVector::UpVector, FMath::DegreesToRadians(200.f * FMath::Clamp(GrabAlpha, 0.f, 1.f))) * Rot;
	}
	Mesh->SetRelativeLocationAndRotation(Loc, Rot);
	Mesh->SetRelativeScale3D(Scale);
}

void UGlowGazeButtonComponent::UpdateRing(float Progress, float DeltaTime)
{
	float Show = Progress;
	float Glow = Progress > 0.f ? 1.5f : 0.f;
	float SizeMul = 1.f;
	if (RingBurstTime >= 0.f)
	{
		// 拿到的瞬間：整圈滿，往外擴大、淡掉
		RingBurstTime += DeltaTime;
		const float A = FMath::Clamp(RingBurstTime / 0.35f, 0.f, 1.f);
		Show = 1.f;
		Glow = 2.5f * (1.f - A);
		SizeMul = 1.f + 0.6f * (1.f - FMath::Square(1.f - A));
		if (A >= 1.f)
		{
			RingBurstTime = -1.f;
			Glow = 0.f;
		}
	}
	RingProgress = Glow > 0.f ? Show : 0.f;

	if (!Ring || !RingMID)
	{
		return;
	}
	if (Glow <= 0.f || !GetVisibleFlag())
	{
		if (Ring->GetVisibleFlag())
		{
			Ring->SetVisibility(false);
		}
		return;
	}

	const UStaticMeshComponent* Mesh = ItemMesh.Get();
	const FVector Center = Mesh ? Mesh->Bounds.Origin : GetComponentLocation();
	const float Radius = ItemRadius;
	const float Size = (RingSize > 0.f ? RingSize : Radius * 1.5f) * SizeMul;
	// 光圈放在食材前面一點（朝玩家），才不會被架子吃掉
	const APawn* Viewer = ViewerGaze.IsValid() ? Cast<APawn>(ViewerGaze->GetOwner()) : nullptr;
	const FVector ToEye = (GetViewerEye(Viewer) - Center).GetSafeNormal();
	Ring->SetWorldLocation(Center + ToEye * (Radius * 0.5f + 2.f));
	if (Ring->Elements.Num() > 0)
	{
		Ring->Elements[0].BaseSizeX = Size;
		Ring->Elements[0].BaseSizeY = Size;
		Ring->MarkRenderStateDirty();
	}
	RingMID->SetScalarParameterValue(TEXT("Progress"), Show);
	RingMID->SetScalarParameterValue(TEXT("Glow"), Glow);
	if (!Ring->GetVisibleFlag())
	{
		Ring->SetVisibility(true);
	}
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

	// 拿起來：往上、往玩家浮，越浮越大，轉半圈
	if (GrabTime >= 0.f)
	{
		GrabTime += DeltaTime;
		const float A = FMath::Clamp(GrabTime / GrabLiftDuration, 0.f, 1.f);
		GrabAlpha = GrabEaseOutBack(A, 1.2f);
		Glow = FMath::Max(Glow, PulseGlow);
		if (A >= 1.f)
		{
			FinishGrab();
		}
	}

	if (RefillTime >= 0.f)
	{
		RefillTime += DeltaTime;
		const float T = FMath::Clamp((RefillTime - RefillDelay) / RefillDuration, 0.f, 1.f);
		// back-out：長回來時衝過頭一點再回來
		ItemPop = T <= 0.f ? 0.f : GrabEaseOutBack(T);
		if (T >= 1.f)
		{
			RefillTime = -1.f;
			ItemPop = 1.f;
		}
	}

	if (IdleBob > 0.f && GetVisibleFlag())
	{
		BobTime += DeltaTime;
	}
	UpdateItemTransform();
	UpdateRing(GrabTime >= 0.f ? 1.f : Progress, DeltaTime);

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

	const bool bBobbing = IdleBob > 0.f && GetVisibleFlag();
	if (!bGazed && PulseTimeLeft <= 0.f && DenyTimeLeft <= 0.f && RefillTime < 0.f && GrabTime < 0.f && RingBurstTime < 0.f && !bBobbing)
	{
		ApplyFeedback(0.f, 1.f);
		UpdateRing(0.f, 0.f);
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
	if (HighlightMID)
	{
		HighlightMID->SetScalarParameterValue(GlowParameterName, Glow);
	}
	SetRelativeScale3D(BaseScale * ScaleMultiplier);
}
