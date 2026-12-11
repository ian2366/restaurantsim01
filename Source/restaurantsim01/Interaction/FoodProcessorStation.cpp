#include "Interaction/FoodProcessorStation.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Core/RestaurantRecipeLibrary.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Interaction/ItemFlyout.h"
#include "Interaction/NeilItemVisuals.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UI/RestaurantHUDActor.h"

#define LOCTEXT_NAMESPACE "FoodProcessorStation"

namespace
{
	const FName TagActionAnim(TEXT("ActionAnim"));
	const FName TagDuringAction(TEXT("DuringAction"));
	const FName TagSquash(TEXT("Squash"));
	const FName TagStreamSource(TEXT("StreamSource"));
	const FString WhilePrefix(TEXT("While_"));

	constexpr int32 MaxDebris = 64; // 碎屑＋水流的水滴共用
	/** 水滴落地壓扁多久 */
	constexpr float SplatTime = 0.1f;
	constexpr float SquashDuration = 0.22f;
	constexpr float DebrisGravity = 980.f;

	FString ItemKey(ERestaurantItem Item)
	{
		return StaticEnum<ERestaurantItem>()->GetNameStringByValue(static_cast<int64>(Item));
	}

	void SetupDisplayComponent(UStaticMeshComponent* Comp)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCanEverAffectNavigation(false);
		Comp->SetGenerateOverlapEvents(false);
	}
}

AFoodProcessorStation::AFoodProcessorStation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // 只有動畫播放時才 Tick

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	ItemDisplay = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemDisplay"));
	ItemDisplay->SetupAttachment(Root);
	SetupDisplayComponent(ItemDisplay);
	ItemDisplay->SetVisibility(false);

	ResultPile = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ResultPile"));
	ResultPile->SetupAttachment(Root);
	SetupDisplayComponent(ResultPile);
	ResultPile->SetVisibility(false);

	WaterCrown = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WaterCrown"));
	WaterCrown->SetupAttachment(Root);
	SetupDisplayComponent(WaterCrown);
	WaterCrown->SetCastShadow(false);
	WaterCrown->SetVisibility(false);

	PoolSurface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PoolSurface"));
	PoolSurface->SetupAttachment(Root);
	SetupDisplayComponent(PoolSurface);
	PoolSurface->SetCastShadow(false);
	PoolSurface->SetVisibility(false);
}

void AFoodProcessorStation::BeginPlay()
{
	Super::BeginPlay();

	TArray<USceneComponent*> Components;
	GetComponents<USceneComponent>(Components);
	for (USceneComponent* Comp : Components)
	{
		if (Comp->ComponentHasTag(TagStreamSource))
		{
			// 只是標記水從哪裡流到哪裡，本身不顯示（以前的圓柱水柱）
			StreamSource = Comp;
			StreamBaseRel = Comp->GetRelativeLocation();
			StreamBaseScale = Comp->GetRelativeScale3D();
			StreamBaseHalfLen = Comp->Bounds.BoxExtent.Z;
			Comp->SetVisibility(false, true);
			continue;
		}
		if (Comp->ComponentHasTag(TagActionAnim))
		{
			AnimComponents.Add(Comp);
			AnimBaseTransforms.Add(Comp->GetRelativeTransform());
			AnimBaseCenters.Add(GetActorTransform().InverseTransformPosition(Comp->Bounds.Origin));
		}
		if (Comp->ComponentHasTag(TagDuringAction))
		{
			DuringActionComponents.Add(Comp);
			Comp->SetVisibility(false, /*bPropagateToChildren*/ true);
		}
		if (Comp->ComponentHasTag(TagSquash))
		{
			SquashComponents.Add(Comp);
			SquashBaseScales.Add(Comp->GetRelativeScale3D());
		}
	}

	ItemDisplayBase = ItemDisplay->GetRelativeTransform();
	ResultPileBase = ResultPile->GetRelativeTransform();

	// 水罩、淺水：水在流的時候才出現；漣漪從水柱落下的地方擴散
	CrownBaseScale = WaterCrown->GetRelativeScale3D();
	WaterCrown->SetVisibility(false);
	PoolSurface->SetVisibility(false);
	const UStaticMesh* PoolMesh = PoolSurface->GetStaticMesh();
	if (PoolMesh && StreamSource && PoolSurface->GetMaterial(0))
	{
		UMaterialInstanceDynamic* PoolMID = PoolSurface->CreateDynamicMaterialInstance(0);
		const FVector Local = PoolSurface->GetComponentTransform().InverseTransformPosition(StreamSource->Bounds.Origin);
		const FBox Box = PoolMesh->GetBoundingBox();
		const FVector Size = Box.GetSize();
		if (PoolMID && Size.X > KINDA_SMALL_NUMBER && Size.Y > KINDA_SMALL_NUMBER)
		{
			PoolMID->SetScalarParameterValue(TEXT("RippleU"), (Local.X - Box.Min.X) / Size.X);
			PoolMID->SetScalarParameterValue(TEXT("RippleV"), (Local.Y - Box.Min.Y) / Size.Y);
		}
	}

	// 髒污／濕亮疊在食材模型上（水槽）
	if (ItemOverlayMaterial)
	{
		OverlayMID = UMaterialInstanceDynamic::Create(ItemOverlayMaterial, this);
		ItemDisplay->SetOverlayMaterial(OverlayMID);
	}
	UpdateOverlayTargets(true);

	// 碎屑元件先建好重複用（世界座標，不跟著站移動）
	for (int32 i = 0; i < MaxDebris; ++i)
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
		SetupDisplayComponent(Comp);
		Comp->SetCastShadow(false);
		Comp->SetupAttachment(Root);
		Comp->SetUsingAbsoluteLocation(true);
		Comp->SetUsingAbsoluteRotation(true);
		Comp->SetUsingAbsoluteScale(true);
		Comp->SetVisibility(false);
		Comp->RegisterComponent();
		DebrisComponents.Add(Comp);
	}
	Debris.SetNum(MaxDebris);

	RefreshWhileVisibility();
	RefreshItemDisplay();

	if (DemoItem != ERestaurantItem::None)
	{
		CustomTimeDilation = DemoTimeDilation;
		GetWorldTimerManager().SetTimer(DemoTimer, [this]()
		{
			IRestaurantInteractable::Execute_Interact(this, UGameplayStatics::GetPlayerPawn(this, 0), DemoItem);
		}, DemoInterval, true, DemoInterval);
	}
}

ERestaurantItem AFoodProcessorStation::GetResultFor(ERestaurantItem Item) const
{
	if (Kind == EFoodProcessKind::Chop)
	{
		return URestaurantRecipeLibrary::GetChoppedResult(Item);
	}
	// 碗的系統刪掉了（#31）：共用的配方表還有「髒碗 → 乾淨的碗」，水槽這邊不收
	if (Item == ERestaurantItem::DirtyBowl || Item == ERestaurantItem::CleanBowl)
	{
		return ERestaurantItem::None;
	}
	return URestaurantRecipeLibrary::GetWashedResult(Item);
}

ERestaurantItem AFoodProcessorStation::GetAcceptedItem() const
{
	const UEnum* Enum = StaticEnum<ERestaurantItem>();
	for (int32 i = 0; i < Enum->NumEnums() - 1; ++i)
	{
		const ERestaurantItem Item = static_cast<ERestaurantItem>(Enum->GetValueByIndex(i));
		if (Item != ERestaurantItem::None && GetResultFor(Item) != ERestaurantItem::None)
		{
			return Item;
		}
	}
	return ERestaurantItem::None;
}

ERestaurantItem AFoodProcessorStation::ResolveItem(APawn* Pawn, ERestaurantItem HeldItem, int32& OutSlot) const
{
	OutSlot = INDEX_NONE;
	if (GetResultFor(HeldItem) != ERestaurantItem::None)
	{
		return HeldItem;
	}
	const URestaurantInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return ERestaurantItem::None;
	}
	// 先找正在切／洗的那種（接著做下去），沒有再找第一個能處理的
	const TArray<ERestaurantItem> Slots = Inventory->GetSlots();
	int32 Found = InProgressItem != ERestaurantItem::None ? Slots.Find(InProgressItem) : INDEX_NONE;
	for (int32 i = 0; Found == INDEX_NONE && i < Slots.Num(); ++i)
	{
		if (GetResultFor(Slots[i]) != ERestaurantItem::None)
		{
			Found = i;
		}
	}
	if (Found == INDEX_NONE)
	{
		return ERestaurantItem::None;
	}
	OutSlot = Found;
	return Slots[Found];
}

FText AFoodProcessorStation::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	int32 Slot = INDEX_NONE;
	const ERestaurantItem Item = ResolveItem(InteractingPawn, HeldItem, Slot);
	if (Item == ERestaurantItem::None)
	{
		// 物品欄裡沒有能處理的東西：說明要什麼
		const ERestaurantItem Needed = GetAcceptedItem();
		return Needed == ERestaurantItem::None ? FText::GetEmpty()
			: FText::Format(LOCTEXT("Need", "需要{0}"), UEnum::GetDisplayValueAsText(Needed));
	}
	HeldItem = Item;
	const FText ItemName = UEnum::GetDisplayValueAsText(HeldItem);
	const FText Verb = Kind == EFoodProcessKind::Chop ? LOCTEXT("Chop", "切") : LOCTEXT("Wash", "洗");
	if (ActionsRequired <= 1)
	{
		return FText::Format(LOCTEXT("OneStep", "{0}{1}"), Verb, ItemName);
	}
	const int32 Done = HeldItem == InProgressItem ? Progress : 0;
	return FText::Format(LOCTEXT("MultiStep", "{0}{1}（{2}/{3}）"), Verb, ItemName, Done + 1, ActionsRequired);
}

bool AFoodProcessorStation::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	// 最後一下還在做（例如菜還在洗）：等它做完、成品飛出去才能放下一個
	if (FinishingItem != ERestaurantItem::None)
	{
		return false;
	}
	int32 Slot = INDEX_NONE;
	return ResolveItem(InteractingPawn, HeldItem, Slot) != ERestaurantItem::None;
}

ERestaurantItem AFoodProcessorStation::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	if (FinishingItem != ERestaurantItem::None)
	{
		return HeldItem;
	}
	int32 Slot = INDEX_NONE;
	const ERestaurantItem Item = ResolveItem(InteractingPawn, HeldItem, Slot);
	if (Item == ERestaurantItem::None)
	{
		return HeldItem;
	}
	if (Slot != INDEX_NONE)
	{
		// 手上選的不是蔥／菜：自動選到物品欄裡那一格來處理。
		// 呼叫的人會把回傳值放回「原本選的那格」，所以這裡回傳原本的東西、自己改那一格
		URestaurantInventoryComponent* Inventory = InteractingPawn->FindComponentByClass<URestaurantInventoryComponent>();
		Inventory->SetSelectedSlot(Slot);
		const ERestaurantItem Out = Interact_Implementation(InteractingPawn, Item);
		if (Out != Item)
		{
			Inventory->SetItemAt(Slot, Out);
		}
		return HeldItem;
	}
	const ERestaurantItem Result = GetResultFor(HeldItem);
	LastPawn = InteractingPawn;

	// 換了別的東西：進度從頭算
	if (HeldItem != InProgressItem)
	{
		InProgressItem = HeldItem;
		Progress = 0;
		ShownCuts = 0;
		ShownChops = 0;
		ClearSlices();
		FinishingItem = ERestaurantItem::None;
		bShowWetMesh = false;
		UpdateOverlayTargets(true); // 新的食材：髒的、乾的
	}

	++Progress;

	if (Progress < ActionsRequired)
	{
		RefreshWhileVisibility();
		RefreshItemDisplay();
		StartAction(false);
		OnActionPerformed(HeldItem, Progress, ActionsRequired);
		return HeldItem; // 還沒好，手上的東西不變
	}

	// 處理好了：最後一刀的動畫播到 Impact 才把食材換成成品飛走
	FinishingItem = HeldItem;
	FinishingResult = Result;
	InProgressItem = ERestaurantItem::None;
	Progress = 0;
	RefreshItemDisplay();
	StartAction(true);
	UE_LOG(LogTemp, Log, TEXT("[Neil] %s: %s -> %s"), *GetActorNameOrLabel(), *ItemKey(HeldItem), *ItemKey(Result));
	OnProcessed(HeldItem, Result);
	// kuoyc 的物品欄：那一格等成品飛到才換、彈一下（最後一刀剁完才飛出來）
	ARestaurantHUDActor::ExpectItemFlyout(this, Result);
	return Result;
}

void AFoodProcessorStation::StartAction(bool bFinal)
{
	AnimTime = 0.f;
	bImpactDone = false;
	bContactDone = false;
	bFinalAction = bFinal;
	ActionStartDone = ActionsRequired > 0 ? static_cast<float>(bFinal ? ActionsRequired - 1 : Progress - 1) / ActionsRequired : 0.f;
	ChopsInAction = 0;
	SubT = 0.f;
	bSubImpacted = false;
	if (ChopsPerAction > 1)
	{
		// 上一下還沒剁完就又按：沒剁到的刀直接算剁過（不補蔥花片）
		const int32 Before = (bFinal ? ActionsRequired - 1 : Progress - 1) * ChopsPerAction;
		ShownChops = FMath::Max(ShownChops, Before);
	}
	if (StreamSource && StreamDropsPerSecond > 0.f)
	{
		if (!bStreamOn)
		{
			StreamClock = 0.f; // 水柱從水龍頭長下來
		}
		bStreamOn = true;
		StreamAccum = 1.f; // 一開始馬上有水
	}
	for (USceneComponent* Comp : DuringActionComponents)
	{
		if (Comp)
		{
			Comp->SetVisibility(true, true);
		}
	}
	SetActorTickEnabled(true);
}

float AFoodProcessorStation::GetAnimAlpha(float T) const
{
	if (!bSnappyAnim)
	{
		return FMath::Sin(T * PI); // 0 → 1 → 0
	}
	if (T >= ImpactTime)
	{
		// 切斷後慢慢抬起
		const float U = (T - ImpactTime) / FMath::Max(1.f - ImpactTime, KINDA_SMALL_NUMBER);
		return 1.f - U * U * (3.f - 2.f * U);
	}
	const bool bHasContact = ContactAlpha > 0.f && ContactTime < ImpactTime;
	if (!bHasContact)
	{
		const float U = T / FMath::Max(ImpactTime, KINDA_SMALL_NUMBER);
		return U * U; // 越來越快剁下去
	}
	// 1) 快速落到食材上 2) 卡住慢慢壓（阻力）3) 最後一下切斷
	const float SnapStart = FMath::Max(ContactTime, ImpactTime - 0.04f);
	const float Pressed = ContactAlpha + 0.12f * (1.f - ContactAlpha);
	if (T < ContactTime)
	{
		const float U = T / FMath::Max(ContactTime, KINDA_SMALL_NUMBER);
		return ContactAlpha * U * U;
	}
	if (T < SnapStart)
	{
		const float U = (T - ContactTime) / FMath::Max(SnapStart - ContactTime, KINDA_SMALL_NUMBER);
		return FMath::Lerp(ContactAlpha, Pressed, U);
	}
	const float U = (T - SnapStart) / FMath::Max(ImpactTime - SnapStart, KINDA_SMALL_NUMBER);
	return FMath::Lerp(Pressed, 1.f, U);
}

void AFoodProcessorStation::OnImpact()
{
	bImpactDone = true;
	SquashTime = 0.f;

	if (bFinalAction)
	{
		ShownCuts = ActionsRequired;
	}
	else
	{
		ShownCuts = Progress;
	}

	UpdateOverlayTargets(false); // 沖到水：髒污開始淡掉、菜變濕

	SpawnDebris(bFinalAction ? DebrisPerAction * 2 : DebrisPerAction);

	if (bFinalAction)
	{
		// 成品從站上彈出來飛向玩家；食材和成品堆（蔥花片）收起來
		FVector From = (bShowResultPile && ResultPile->IsVisible())
			? ResultPile->Bounds.Origin
			: ItemDisplay->Bounds.Origin;
		FVector SliceSum = FVector::ZeroVector;
		int32 SliceNum = 0;
		for (int32 i = 0; i < Debris.Num(); ++i)
		{
			if (Debris[i].bSlice && Debris[i].Life > 0.f)
			{
				SliceSum += DebrisComponents[i]->GetComponentLocation();
				++SliceNum;
			}
		}
		if (SliceNum > 0)
		{
			From = SliceSum / SliceNum + FVector(0.f, 0.f, 2.f);
		}
		ClearSlices();
		ShownChops = 0;
		if (AItemFlyout* Flyout = AItemFlyout::Spawn(this, FinishingResult, From, LastPawn.Get()))
		{
			Flyout->CustomTimeDilation = CustomTimeDilation; // 慢動作檢查時一起變慢
		}
		FinishingItem = ERestaurantItem::None;
		ShownCuts = 0;
		bShowWetMesh = false;
		UpdateOverlayTargets(true);
		RefreshWhileVisibility();
		RefreshItemDisplay();
		UNeilItemVisuals::PlaySound(this, CompleteSound, From, 0.04f);
	}
	else
	{
		RefreshItemDisplay();
	}

	if (ChopsPerAction <= 1)
	{
		UNeilItemVisuals::PlaySound(this, ActionSound, ItemDisplay->GetComponentLocation());
	}
	UNeilItemVisuals::Rumble(LastPawn.Get(), bFinalAction ? FMath::Min(ImpactRumble * 1.6f, 1.f) : ImpactRumble, bFinalAction ? 0.15f : 0.08f);
}

void AFoodProcessorStation::OnSubChop()
{
	++ShownChops;
	SquashTime = 0.f;
	SpawnSlices(SlicesPerChop);
	SpawnImpactLines();
	UNeilItemVisuals::PlaySound(this, ActionSound, ItemDisplay->GetComponentLocation(), 0.12f);
	UNeilItemVisuals::Rumble(LastPawn.Get(), ImpactRumble * 0.5f, 0.04f);
}

float AFoodProcessorStation::GetCutFraction(int32 Chops) const
{
	const int32 Total = ActionsRequired * FMath::Max(ChopsPerAction, 1);
	return Total > 0 ? FMath::Clamp(static_cast<float>(Chops) / Total, 0.f, 1.f) : 0.f;
}

bool AFoodProcessorStation::GetCutFront(int32 Chops, FVector& OutFront, FVector& OutAxis) const
{
	const UStaticMesh* Mesh = ItemDisplay->GetStaticMesh();
	if (!Mesh || !ItemDisplay->IsVisible())
	{
		return false;
	}
	// 跟 UpdateItemTransforms 一樣的算法：沿最長軸縮短、往 +軸那端靠，切口是 -軸那端
	const float Fit = UNeilItemVisuals::GetFitScale(Mesh, ItemDisplaySize);
	const FBox Box = Mesh->GetBoundingBox();
	const FVector Size = Box.GetSize();
	const int32 Axis = Size.X >= Size.Y ? (Size.X >= Size.Z ? 0 : 2) : (Size.Y >= Size.Z ? 1 : 2);
	const float Remain = 1.f - ShrinkAmount * GetCutFraction(Chops);
	FVector Local = Box.GetCenter() * Fit;
	Local[Axis] = Box.Min[Axis] * Fit * Remain + Size[Axis] * Fit * (1.f - Remain) * 0.5f;
	FVector LocalAxis = FVector::ZeroVector;
	LocalAxis[Axis] = 1.f;
	const USceneComponent* Parent = ItemDisplay->GetAttachParent();
	const FTransform ParentXf = Parent ? Parent->GetComponentTransform() : GetActorTransform();
	OutFront = ParentXf.TransformPosition(ItemDisplayBase.GetLocation() + ItemDisplayBase.GetRotation().RotateVector(Local));
	OutAxis = ParentXf.TransformVectorNoScale(ItemDisplayBase.GetRotation().RotateVector(LocalAxis)).GetSafeNormal();
	return true;
}

FVector AFoodProcessorStation::GetKnifeTravelTarget() const
{
	if (!bKnifeFollowsCut || ChopsPerAction <= 1 || AnimBaseCenters.Num() == 0)
	{
		return FVector::ZeroVector;
	}
	FVector Front, Axis;
	if (!GetCutFront(ShownChops + 1, Front, Axis))
	{
		return FVector::ZeroVector;
	}
	if (AnimTime >= 0.f && bSubImpacted)
	{
		// 剛剁完抬刀時，刀從剛切的地方移到下一刀
		FVector Prev, PrevAxis;
		if (GetCutFront(ShownChops, Prev, PrevAxis))
		{
			const float I = FMath::Clamp(ImpactTime, 0.05f, 0.95f);
			const float U = FMath::Clamp((SubT - I) / (1.f - I), 0.f, 1.f);
			Front = FMath::Lerp(Prev, Front, U * U * (3.f - 2.f * U));
		}
	}
	const FVector Blade = GetActorTransform().TransformPosition(AnimBaseCenters[0]);
	return Axis * (FVector::DotProduct(Front - Blade, Axis) + KnifeCutOffset);
}

void AFoodProcessorStation::SpawnSlices(int32 Count)
{
	UStaticMesh* Mesh = SliceMesh ? SliceMesh.Get() : DebrisMesh.Get();
	UMaterialInterface* Mat = SliceMaterial ? SliceMaterial.Get() : DebrisMaterial.Get();
	const UStaticMesh* ItemMesh = ItemDisplay->GetStaticMesh();
	FVector Front, Axis;
	if (!Mesh || !ItemMesh || Count <= 0 || !GetCutFront(ShownChops, Front, Axis))
	{
		return;
	}
	// 片的直徑 = 食材的粗細
	const float Fit = UNeilItemVisuals::GetFitScale(ItemMesh, ItemDisplaySize);
	const FVector ItemSize = ItemMesh->GetBoundingBox().GetSize();
	const int32 LongAxis = ItemSize.X >= ItemSize.Y ? (ItemSize.X >= ItemSize.Z ? 0 : 2) : (ItemSize.Y >= ItemSize.Z ? 1 : 2);
	// 蔥葉會散開，取比較細的那一邊
	const float Diameter = FMath::Min(ItemSize[(LongAxis + 1) % 3], ItemSize[(LongAxis + 2) % 3]) * Fit;
	const FVector MeshSize = Mesh->GetBoundingBox().GetSize();
	const FVector Scale(Diameter / FMath::Max(MeshSize.X, 0.01f), Diameter / FMath::Max(MeshSize.Y, 0.01f), SliceThickness / FMath::Max(MeshSize.Z, 0.01f));
	const float FloorZ = ItemDisplay->Bounds.Origin.Z - ItemDisplay->Bounds.BoxExtent.Z;
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Axis).GetSafeNormal();
	USceneComponent* Knife = AnimComponents.Num() > 0 ? AnimComponents[0].Get() : nullptr;

	int32 Spawned = 0;
	for (int32 i = 0; i < DebrisComponents.Num() && Spawned < Count; ++i)
	{
		FDebris& D = Debris[i];
		if (D.Life > 0.f)
		{
			continue;
		}
		D = FDebris();
		UStaticMeshComponent* Comp = DebrisComponents[i];
		Comp->SetStaticMesh(Mesh);
		Comp->EmptyOverrideMaterials();
		if (Mat)
		{
			for (int32 m = 0; m < Comp->GetNumMaterials(); ++m)
			{
				Comp->SetMaterial(m, Mat);
			}
		}
		// 片立著（圓面朝切口），在切口往切掉那邊一片厚的地方
		const FVector Center = Front - Axis * SliceThickness * (Spawned + 0.5f);
		const FQuat Rot = FQuat(Axis, FMath::FRandRange(0.f, 2.f * PI)) * FRotationMatrix::MakeFromZ(Axis).ToQuat();
		const FVector SliceScale = Scale * FMath::FRandRange(0.9f, 1.05f);
		D.bSlice = true;
		D.MaxLife = 1000.f; // 躺在砧板上直到做好
		D.Life = D.MaxLife;
		D.Scale = SliceScale;
		D.FloorZ = FloorZ;
		D.RestRot = FQuat(FVector::UpVector, FMath::FRandRange(0.f, 2.f * PI)) * FQuat(FVector::ForwardVector, FMath::FRandRange(-0.25f, 0.25f));
		D.RestZ = FloorZ + SliceThickness * FMath::FRandRange(0.5f, 1.6f); // 有的疊在別片上
		const FTransform World(Rot, Center, SliceScale);
		if (Knife && FMath::FRand() < SliceStickChance)
		{
			// 黏在刀面上，跟著刀抬起來，過一下才掉
			D.StickLeft = FMath::FRandRange(0.1f, 0.25f);
			D.StickLocal = World.GetRelativeTransform(Knife->GetComponentTransform());
		}
		else
		{
			// 往切掉的那邊彈開，翻滾著落在砧板上
			D.Velocity = -Axis * FMath::FRandRange(8.f, 30.f) + Side * FMath::FRandRange(-12.f, 12.f) + FVector(0.f, 0.f, FMath::FRandRange(25.f, 55.f));
			D.Spin = FRotator(FMath::FRandRange(-540.f, 540.f), FMath::FRandRange(-200.f, 200.f), FMath::FRandRange(-540.f, 540.f));
		}
		Comp->SetWorldTransform(World);
		Comp->SetVisibility(true);
		++Spawned;
	}
}

void AFoodProcessorStation::SpawnImpactLines()
{
	UStaticMesh* Mesh = SliceMesh ? SliceMesh.Get() : DebrisMesh.Get();
	FVector Front, Axis;
	if (!Mesh || !ImpactLineMaterial || ImpactLineCount <= 0 || !GetCutFront(ShownChops, Front, Axis))
	{
		return;
	}
	// 刀口在食材頂上
	const FVector Hit(Front.X, Front.Y, ItemDisplay->Bounds.Origin.Z + ItemDisplay->Bounds.BoxExtent.Z * 0.3f);
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Axis).GetSafeNormal();
	const FVector MeshSize = Mesh->GetBoundingBox().GetSize();
	int32 Spawned = 0;
	for (int32 i = 0; i < DebrisComponents.Num() && Spawned < ImpactLineCount; ++i)
	{
		FDebris& D = Debris[i];
		if (D.Life > 0.f)
		{
			continue;
		}
		D = FDebris();
		// 往切掉的那一側（刀不會擋到）放射：左右散開、往上翹
		const float Sign = (Spawned % 2 == 0) ? 1.f : -1.f;
		const float Spread = (Spawned / 2 + FMath::FRandRange(0.2f, 0.8f)) / FMath::Max((ImpactLineCount + 1) / 2, 1);
		const float Yaw = FMath::DegreesToRadians(Sign * FMath::Lerp(25.f, 80.f, Spread));
		const float Pitch = FMath::DegreesToRadians(FMath::FRandRange(15.f, 45.f));
		const FVector Flat = -Axis * FMath::Cos(Yaw) + Side * FMath::Sin(Yaw);
		const FVector Dir = (Flat * FMath::Cos(Pitch) + FVector::UpVector * FMath::Sin(Pitch)).GetSafeNormal();
		D.bLine = true;
		D.MaxLife = FMath::FRandRange(0.12f, 0.16f);
		D.Life = D.MaxLife;
		D.Velocity = Dir;
		D.FloorZ = 0.f;
		D.RestZ = 0.f;
		D.StickLocal = FTransform(Hit); // 射出的起點
		D.Scale = FVector(0.6f / FMath::Max(MeshSize.X, 0.01f), 0.6f / FMath::Max(MeshSize.Y, 0.01f), 6.f / FMath::Max(MeshSize.Z, 0.01f));
		UStaticMeshComponent* Comp = DebrisComponents[i];
		Comp->SetStaticMesh(Mesh);
		Comp->EmptyOverrideMaterials();
		for (int32 m = 0; m < Comp->GetNumMaterials(); ++m)
		{
			Comp->SetMaterial(m, ImpactLineMaterial);
		}
		Comp->SetWorldLocationAndRotation(Hit + Dir * 5.f, FRotationMatrix::MakeFromZ(Dir).Rotator());
		Comp->SetWorldScale3D(D.Scale);
		Comp->SetVisibility(true);
		++Spawned;
	}
}

void AFoodProcessorStation::ClearSlices()
{
	for (int32 i = 0; i < Debris.Num(); ++i)
	{
		if (Debris[i].bSlice)
		{
			Debris[i] = FDebris();
			DebrisComponents[i]->SetVisibility(false);
		}
	}
}

int32 AFoodProcessorStation::GetSliceCount() const
{
	int32 Count = 0;
	for (const FDebris& D : Debris)
	{
		Count += (D.bSlice && D.Life > 0.f) ? 1 : 0;
	}
	return Count;
}

void AFoodProcessorStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	bool bBusy = false;

	if (AnimTime >= 0.f && ChopsPerAction > 1)
	{
		// 連剁：一下裡快速剁 ChopsPerAction 刀，刀一路往前推
		AnimTime += DeltaSeconds;
		const float T = FMath::Clamp(AnimTime / ActionAnimDuration, 0.f, 1.f);
		const int32 N = ChopsPerAction;
		const float I = FMath::Clamp(ImpactTime, 0.05f, 0.95f);
		while (ChopsInAction < N && T >= (ChopsInAction + I) / N)
		{
			++ChopsInAction;
			OnSubChop();
			if (ChopsInAction == N)
			{
				OnImpact(); // 最後一刀：進度、成品飛出去
			}
		}
		const float Seg = T * N;
		const int32 K = FMath::Min(FMath::FloorToInt(Seg), N - 1);
		SubT = T >= 1.f ? 1.f : FMath::Clamp(Seg - K, 0.f, 1.f);
		bSubImpacted = K < ChopsInAction;
		KnifeTravel = FMath::VInterpTo(KnifeTravel, GetKnifeTravelTarget(), DeltaSeconds, 40.f);
		float Alpha;
		if (!bSubImpacted)
		{
			const float U = FMath::Clamp(SubT / I, 0.f, 1.f);
			Alpha = U * U; // 越來越快剁下去
		}
		else
		{
			const float U = FMath::Clamp((SubT - I) / (1.f - I), 0.f, 1.f);
			Alpha = 1.f - U * U * (3.f - 2.f * U);
		}
		ApplyAnim(Alpha);
		UpdateItemTransforms(T);
		if (T >= 1.f)
		{
			AnimTime = -1.f;
			SubT = 1.f;
			bSubImpacted = true;
			ApplyAnim(0.f);
			UpdateItemTransforms(1.f);
			HoldLeft = DuringActionHold;
		}
		else
		{
			bBusy = true;
		}
	}
	else if (AnimTime >= 0.f)
	{
		AnimTime += DeltaSeconds;
		const float T = FMath::Clamp(AnimTime / ActionAnimDuration, 0.f, 1.f);
		const bool bHasContact = bSnappyAnim && ContactAlpha > 0.f && ContactTime < ImpactTime;
		if (bHasContact && !bContactDone && T >= ContactTime)
		{
			// 刀碰到食材：輕震一下
			bContactDone = true;
			UNeilItemVisuals::Rumble(LastPawn.Get(), ImpactRumble * 0.3f, 0.05f);
		}
		if (bHasContact && bContactDone && !bImpactDone)
		{
			// 壓著的時候食材慢慢被壓扁
			const float U = FMath::Clamp((T - ContactTime) / FMath::Max(ImpactTime - ContactTime, KINDA_SMALL_NUMBER), 0.f, 1.f);
			CurrentSquash = 0.6f * U;
		}
		if (!bImpactDone)
		{
			UpdateOverlayDuringAction(T);
		}
		if (!bImpactDone && T >= ImpactTime)
		{
			OnImpact();
		}
		ApplyAnim(GetAnimAlpha(T));
		UpdateItemTransforms(T);

		if (T >= 1.f)
		{
			AnimTime = -1.f;
			ApplyAnim(0.f);
			UpdateItemTransforms(1.f);
			HoldLeft = DuringActionHold; // 水再流一下；0 = 馬上收（砧板）
		}
		else
		{
			bBusy = true;
		}
	}

	if (AnimTime < 0.f && ChopsPerAction > 1 && bKnifeFollowsCut)
	{
		// 刀移到下一刀的位置（做好時回原位）
		const FVector Target = GetKnifeTravelTarget();
		if (!KnifeTravel.Equals(Target, 0.05f))
		{
			KnifeTravel = FMath::VInterpTo(KnifeTravel, Target, DeltaSeconds, 15.f);
			ApplyAnim(0.f);
			bBusy = true;
		}
	}

	if (AnimTime < 0.f && HoldLeft >= 0.f)
	{
		HoldLeft -= DeltaSeconds;
		if (HoldLeft < 0.f)
		{
			bStreamOn = false;
			UpdateStreamColumn(false);
			for (USceneComponent* Comp : DuringActionComponents)
			{
				if (Comp)
				{
					Comp->SetVisibility(false, true);
				}
			}
		}
		else
		{
			bBusy = true;
		}
	}

	if (SquashTime >= 0.f)
	{
		SquashTime += DeltaSeconds;
		const float U = FMath::Clamp(SquashTime / SquashDuration, 0.f, 1.f);
		// 壓扁後彈回、略為回彈一下
		const float K = (1.f - U) * (1.f - U) * FMath::Cos(U * 2.5f * PI);
		CurrentSquash = U >= 1.f ? 0.f : K;
		for (int32 i = 0; i < SquashComponents.Num(); ++i)
		{
			if (USceneComponent* Comp = SquashComponents[i])
			{
				const FVector& Base = SquashBaseScales[i];
				Comp->SetRelativeScale3D(FVector(
					Base.X * (1.f + 0.5f * SquashAmount * K),
					Base.Y * (1.f + 0.5f * SquashAmount * K),
					Base.Z * (1.f - SquashAmount * K)));
			}
		}
		UpdateItemTransforms(AnimTime >= 0.f ? FMath::Clamp(AnimTime / ActionAnimDuration, 0.f, 1.f) : 1.f);
		if (U >= 1.f)
		{
			SquashTime = -1.f;
		}
		else
		{
			bBusy = true;
		}
	}

	if (TickOverlay(DeltaSeconds))
	{
		bBusy = true;
	}

	if (bStreamOn)
	{
		StreamClock += DeltaSeconds;
		StreamAccum += DeltaSeconds * StreamDropsPerSecond;
		if (bStreamColumn)
		{
			UpdateStreamColumn(true);
			const FVector Contact(StreamSource->Bounds.Origin.X, StreamSource->Bounds.Origin.Y, GetStreamContactZ());
			while (StreamAccum >= 1.f)
			{
				SpawnSplashDrop(Contact, false);
				StreamAccum -= 1.f;
			}
			// 菜被拿起來時底下滴水
			const float T = AnimTime >= 0.f ? FMath::Clamp(AnimTime / ActionAnimDuration, 0.f, 1.f) : 1.f;
			if (ItemDisplay->IsVisible() && GetItemLift(T) > 1.f)
			{
				DripAccum += DeltaSeconds * 18.f;
				const FBoxSphereBounds& B = ItemDisplay->Bounds;
				while (DripAccum >= 1.f)
				{
					SpawnSplashDrop(B.Origin + FVector(FMath::FRandRange(-0.4f, 0.4f) * B.BoxExtent.X, FMath::FRandRange(-0.4f, 0.4f) * B.BoxExtent.Y, -B.BoxExtent.Z * 0.8f), true);
					DripAccum -= 1.f;
				}
			}
		}
		else
		{
			while (StreamAccum >= 1.f)
			{
				SpawnStreamDrop();
				StreamAccum -= 1.f;
			}
		}
		bBusy = true;
	}

	TickDebris(DeltaSeconds);
	for (const FDebris& D : Debris)
	{
		if (D.Life > 0.f && !D.bResting)
		{
			bBusy = true;
			break;
		}
	}

	if (!bBusy)
	{
		SetActorTickEnabled(false);
	}
}

void AFoodProcessorStation::ApplyAnim(float Alpha)
{
	for (int32 i = 0; i < AnimComponents.Num(); ++i)
	{
		if (USceneComponent* Comp = AnimComponents[i])
		{
			const FTransform& Base = AnimBaseTransforms[i];
			FVector Travel = FVector::ZeroVector;
			if (!KnifeTravel.IsNearlyZero())
			{
				const USceneComponent* Parent = Comp->GetAttachParent();
				Travel = (Parent ? Parent->GetComponentTransform() : GetActorTransform()).InverseTransformVector(KnifeTravel);
			}
			Comp->SetRelativeLocationAndRotation(
				Base.GetLocation() + ActionAnimOffset * Alpha + Travel,
				(Base.Rotator() + ActionAnimRotation * Alpha));
		}
	}
}

void AFoodProcessorStation::UpdateItemTransforms(float T)
{
	if (!ItemDisplay->IsVisible())
	{
		return;
	}
	// Impact 後跳一下；整個動作期間照 ItemWobble 翻動
	const float AfterImpact = bImpactDone && ImpactTime < 1.f ? (T - ImpactTime) / (1.f - ImpactTime) : 0.f;
	float Hop = bImpactDone ? ItemHop * FMath::Sin(FMath::Clamp(AfterImpact, 0.f, 1.f) * PI) : 0.f;
	if (ChopsPerAction > 1)
	{
		// 連剁：每一刀都輕輕跳一下
		const float I = FMath::Clamp(ImpactTime, 0.05f, 0.95f);
		const float U = FMath::Clamp((SubT - I) / (1.f - I), 0.f, 1.f);
		Hop = (AnimTime >= 0.f && bSubImpacted) ? ItemHop * 0.35f * FMath::Sin(U * PI) : 0.f;
	}
	const float Wobble = FMath::Sin(T * 2.f * PI * ItemWobbleCycles);

	FVector Loc = ItemDisplayBase.GetLocation();
	FRotator Rot = ItemDisplayBase.Rotator() + ItemWobble * Wobble;

	// 切短：沿模型最長的軸縮短，並往另一端移，看起來像從刀那邊被切掉
	FVector Scale = ItemDisplay->GetRelativeScale3D();
	if (const UStaticMesh* Mesh = ItemDisplay->GetStaticMesh())
	{
		const float Fit = UNeilItemVisuals::GetFitScale(Mesh, ItemDisplaySize);
		Scale = FVector(Fit);
		if (bShrinkItemWithProgress && ActionsRequired > 0)
		{
			const FVector Size = Mesh->GetBoundingBox().GetSize();
			const int32 Axis = Size.X >= Size.Y ? (Size.X >= Size.Z ? 0 : 2) : (Size.Y >= Size.Z ? 1 : 2);
			const float Remain = 1.f - ShrinkAmount * GetCutFraction(ChopsPerAction > 1 ? ShownChops : ShownCuts);
			Scale[Axis] = Fit * Remain;
			FVector Shift = FVector::ZeroVector;
			Shift[Axis] = Size[Axis] * Fit * (1.f - Remain) * 0.5f;
			Loc += ItemDisplayBase.GetRotation().RotateVector(Shift);
		}
	}
	Loc.Z += Hop + GetItemLift(T);
	// 被剁到時食材也扁一下（比砧板明顯）
	Scale.Z *= 1.f - SquashAmount * CurrentSquash;
	Scale.X *= 1.f + 0.5f * SquashAmount * CurrentSquash;
	ItemDisplay->SetRelativeLocationAndRotation(Loc, Rot);
	ItemDisplay->SetRelativeScale3D(Scale);
}

void AFoodProcessorStation::UpdateOverlayTargets(bool bSnap)
{
	const float Done = ActionsRequired > 0 ? FMath::Clamp(static_cast<float>(ShownCuts) / ActionsRequired, 0.f, 1.f) : 0.f;
	TargetDirt = 1.f - Done;
	TargetWet = ShownCuts > 0 ? 1.f : 0.f;
	if (bSnap)
	{
		ItemDirt = TargetDirt;
		ItemWet = TargetWet;
		ApplyOverlayParams();
	}
	else
	{
		SetActorTickEnabled(true);
	}
}

bool AFoodProcessorStation::TickOverlay(float DeltaSeconds)
{
	if (ItemDirt == TargetDirt && ItemWet == TargetWet)
	{
		return false;
	}
	ItemDirt = FMath::FInterpConstantTo(ItemDirt, TargetDirt, DeltaSeconds, OverlayFadeSpeed);
	ItemWet = FMath::FInterpConstantTo(ItemWet, TargetWet, DeltaSeconds, OverlayFadeSpeed * 2.f);
	ApplyOverlayParams();
	return ItemDirt != TargetDirt || ItemWet != TargetWet;
}

void AFoodProcessorStation::ApplyOverlayParams()
{
	if (OverlayMID)
	{
		static const FName DirtParam(TEXT("Dirt"));
		static const FName WetParam(TEXT("Wet"));
		OverlayMID->SetScalarParameterValue(DirtParam, ItemDirt);
		OverlayMID->SetScalarParameterValue(WetParam, ItemWet);
		// 沖乾淨的部分變得鮮豔有光澤（濕了才開始）
		static const FName FreshParam(TEXT("Fresh"));
		OverlayMID->SetScalarParameterValue(FreshParam, ItemWet * (1.f - ItemDirt));
	}
}

void AFoodProcessorStation::RefreshItemDisplay()
{
	const ERestaurantItem Shown = FinishingItem != ERestaurantItem::None ? FinishingItem : InProgressItem;
	if (Shown == ERestaurantItem::None)
	{
		ItemDisplay->SetVisibility(false);
		ResultPile->SetVisibility(false);
		return;
	}

	ItemDisplay->SetRelativeTransform(ItemDisplayBase);
	// 水槽：沖到水之後就換成帶水珠的「洗過的菜」模型
	ERestaurantItem MeshItem = Shown;
	if (bShowResultMeshAfterFirstAction && (ShownCuts > 0 || bShowWetMesh))
	{
		const ERestaurantItem Result = GetResultFor(Shown);
		if (Result != ERestaurantItem::None)
		{
			MeshItem = Result;
		}
	}
	UNeilItemVisuals::ApplyItemMesh(ItemDisplay, MeshItem, ItemDisplaySize);
	if (OverlayMID)
	{
		ItemDisplay->SetOverlayMaterial(OverlayMID); // 站自己控制髒污／濕亮／新鮮
	}
	UpdateItemTransforms(AnimTime >= 0.f ? FMath::Clamp(AnimTime / ActionAnimDuration, 0.f, 1.f) : 1.f);

	// 成品堆：切越多刀越大，第一刀之前不出現
	const bool bSlicePile = ChopsPerAction > 1 && SlicesPerChop > 0; // 蔥花片自己堆在砧板上
	if (bShowResultPile && !bSlicePile && ShownCuts > 0 && ActionsRequired > 0)
	{
		const ERestaurantItem Result = GetResultFor(Shown);
		ResultPile->SetRelativeTransform(ResultPileBase);
		const float Fraction = FMath::Lerp(0.45f, 1.f, static_cast<float>(ShownCuts - 1) / FMath::Max(ActionsRequired - 1, 1));
		UNeilItemVisuals::ApplyItemMesh(ResultPile, Result, ResultPileSize * Fraction);
	}
	else
	{
		ResultPile->SetVisibility(false);
	}
}

void AFoodProcessorStation::SpawnDebris(int32 Count)
{
	const ERestaurantItem Source = bFinalAction ? FinishingResult : GetResultFor(InProgressItem);
	UStaticMesh* Mesh = DebrisMesh ? DebrisMesh.Get() : UNeilItemVisuals::GetItemMesh(Source);
	if (!Mesh || Count <= 0)
	{
		return;
	}
	const FVector Scale = UNeilItemVisuals::GetFitScale(Mesh, DebrisSize) * DebrisShape;
	const FVector Origin = ItemDisplay->IsVisible() ? ItemDisplay->Bounds.Origin : ItemDisplay->GetComponentLocation();
	const float FloorZ = ItemDisplay->IsVisible() ? ItemDisplay->Bounds.Origin.Z - ItemDisplay->Bounds.BoxExtent.Z : Origin.Z;

	int32 Spawned = 0;
	for (int32 i = 0; i < DebrisComponents.Num() && Spawned < Count; ++i)
	{
		FDebris& D = Debris[i];
		if (D.Life > 0.f)
		{
			continue;
		}
		D = FDebris();
		UStaticMeshComponent* Comp = DebrisComponents[i];
		Comp->SetStaticMesh(Mesh);
		Comp->EmptyOverrideMaterials();
		if (DebrisMaterial)
		{
			for (int32 m = 0; m < Comp->GetNumMaterials(); ++m)
			{
				Comp->SetMaterial(m, DebrisMaterial);
			}
		}
		const FVector Dir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
		D.Velocity = Dir * DebrisSpeed * FMath::FRandRange(0.3f, 0.7f) + FVector(0, 0, DebrisSpeed * FMath::FRandRange(0.7f, 1.1f));
		D.Spin = FRotator(FMath::FRandRange(-720.f, 720.f), FMath::FRandRange(-720.f, 720.f), FMath::FRandRange(-720.f, 720.f));
		D.MaxLife = FMath::FRandRange(0.45f, 0.75f);
		D.Life = D.MaxLife;
		D.Scale = Scale * FMath::FRandRange(0.7f, 1.2f);
		D.FloorZ = FloorZ;
		D.Splat = 0.f;
		D.Stretch = DebrisStretch;
		D.SpeedRef = FMath::Max(DebrisSpeed, 1.f);
		D.bStream = false;
		D.bSplash = false;
		Comp->SetWorldLocationAndRotation(Origin + Dir * 2.f, FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f));
		Comp->SetWorldScale3D(D.Scale);
		Comp->SetVisibility(true);
		++Spawned;
	}
}

void AFoodProcessorStation::TickDebris(float DeltaSeconds)
{
	for (int32 i = 0; i < Debris.Num(); ++i)
	{
		FDebris& D = Debris[i];
		if (D.Life <= 0.f)
		{
			continue;
		}
		UStaticMeshComponent* Comp = DebrisComponents[i];
		if (D.bSlice)
		{
			TickSlice(D, Comp, DeltaSeconds);
			continue;
		}
		if (D.bLine)
		{
			// 速度線：往外射、越來越細短
			D.Life -= DeltaSeconds;
			if (D.Life <= 0.f)
			{
				Comp->SetVisibility(false);
				D = FDebris();
				continue;
			}
			const float U = 1.f - D.Life / D.MaxLife;
			const float Ease = 1.f - (1.f - U) * (1.f - U);
			Comp->SetWorldLocation(D.StickLocal.GetLocation() + D.Velocity * (5.f + 7.f * Ease));
			Comp->SetWorldScale3D(D.Scale * FVector(1.f - 0.5f * U, 1.f - 0.5f * U, 1.f - 0.8f * U));
			continue;
		}
		D.Life -= DeltaSeconds;
		if (D.Life <= 0.f)
		{
			Comp->SetVisibility(false);
			continue;
		}
		D.Velocity.Z -= DebrisGravity * DeltaSeconds;
		FVector Loc = Comp->GetComponentLocation() + D.Velocity * DeltaSeconds;
		if (Loc.Z < D.FloorZ && D.Velocity.Z < 0.f && D.bStream)
		{
			// 水流打到菜（或水槽底）：濺開成幾顆小水花
			D.bStream = false;
			Loc.Z = D.FloorZ;
			const FVector Dir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
			D.Velocity = Dir * FMath::FRandRange(25.f, 55.f) + FVector(0.f, 0.f, FMath::FRandRange(30.f, 60.f));
			D.MaxLife = FMath::FRandRange(0.15f, 0.25f);
			D.Life = D.MaxLife;
			D.Scale *= 0.6f;
			D.Splat = SplatTime;
		}
		else if (Loc.Z < D.FloorZ && D.Velocity.Z < 0.f)
		{
			// 落到檯面彈一下
			Loc.Z = D.FloorZ;
			D.Velocity.Z *= -0.35f;
			D.Velocity.X *= 0.5f;
			D.Velocity.Y *= 0.5f;
			D.Spin *= 0.5f;
			D.Splat = SplatTime;
			if (D.bSplash)
			{
				D.Life = FMath::Min(D.Life, 0.06f); // 水花落回水面就沒了
			}
		}
		const float Fade = FMath::Clamp(D.Life / (D.MaxLife * 0.3f), 0.f, 1.f); // 最後 30% 縮小消失
		if (D.Stretch > 0.f)
		{
			// 水滴：沿速度方向拉長（體積不變），落地那一下壓扁
			float Stretch = 1.f + D.Stretch * FMath::Min(D.Velocity.Size() / D.SpeedRef, 1.5f);
			FVector Axis = D.Velocity.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			if (D.Splat > 0.f)
			{
				Stretch = 1.f - 0.55f * (D.Splat / SplatTime);
				Axis = FVector::UpVector;
				D.Splat -= DeltaSeconds;
			}
			const float Side = 1.f / FMath::Sqrt(Stretch);
			Comp->SetWorldLocationAndRotation(Loc, FRotationMatrix::MakeFromZ(Axis).Rotator());
			Comp->SetWorldScale3D(D.Scale * FVector(Side, Side, Stretch) * Fade);
		}
		else
		{
			Comp->SetWorldLocationAndRotation(Loc, Comp->GetComponentRotation() + D.Spin * DeltaSeconds);
			Comp->SetWorldScale3D(D.Scale * Fade);
		}
	}
}

void AFoodProcessorStation::TickSlice(FDebris& D, UStaticMeshComponent* Comp, float DeltaSeconds)
{
	if (D.bResting)
	{
		return;
	}
	USceneComponent* Knife = AnimComponents.Num() > 0 ? AnimComponents[0].Get() : nullptr;
	if (D.StickLeft > 0.f)
	{
		// 黏在刀面上跟著刀走
		D.StickLeft -= DeltaSeconds;
		if (Knife)
		{
			const FTransform World = D.StickLocal * Knife->GetComponentTransform();
			Comp->SetWorldLocationAndRotation(World.GetLocation(), World.GetRotation());
		}
		if (D.StickLeft <= 0.f || !Knife)
		{
			// 從刀面滑落
			D.Velocity = FVector(FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-8.f, 8.f), FMath::FRandRange(-10.f, 10.f));
			D.Spin = FRotator(FMath::FRandRange(-360.f, 360.f), 0.f, FMath::FRandRange(-360.f, 360.f));
		}
		return;
	}
	FVector Loc = Comp->GetComponentLocation();
	FQuat Rot = Comp->GetComponentQuat();
	const bool bLanded = D.Splat > 0.f;
	if (!bLanded)
	{
		D.Velocity.Z -= DebrisGravity * DeltaSeconds;
		Loc += D.Velocity * DeltaSeconds;
		Rot = (D.Spin * DeltaSeconds).Quaternion() * Rot;
		if (Loc.Z <= D.RestZ && D.Velocity.Z < 0.f)
		{
			Loc.Z = D.RestZ;
			if (D.Velocity.Z < -90.f)
			{
				// 彈一下
				D.Velocity.Z *= -0.3f;
				D.Velocity.X *= 0.4f;
				D.Velocity.Y *= 0.4f;
				D.Spin *= 0.4f;
			}
			else
			{
				D.Splat = 1.f; // 落地，開始躺平
				D.Velocity = FVector::ZeroVector;
			}
		}
	}
	else
	{
		// 倒下躺平在砧板上
		Rot = FQuat::Slerp(Rot, D.RestRot, FMath::Min(1.f, DeltaSeconds * 18.f));
		if (Rot.AngularDistance(D.RestRot) < 0.03f)
		{
			Rot = D.RestRot;
			D.bResting = true;
		}
	}
	Comp->SetWorldLocationAndRotation(Loc, Rot);
}

void AFoodProcessorStation::SpawnStreamDrop()
{
	UStaticMesh* Mesh = StreamMesh ? StreamMesh.Get() : DebrisMesh.Get();
	if (!Mesh || !StreamSource)
	{
		return;
	}
	for (int32 i = 0; i < DebrisComponents.Num(); ++i)
	{
		FDebris& D = Debris[i];
		if (D.Life > 0.f)
		{
			continue;
		}
		D = FDebris();
		const FBoxSphereBounds& B = StreamSource->Bounds;
		// 水流慢慢左右晃，加一點亂數，看起來是流動的水而不是一根棍子
		const FVector Sway(
			StreamSway * FMath::Sin(StreamClock * 7.f) + FMath::FRandRange(-0.15f, 0.15f),
			StreamSway * 0.6f * FMath::Cos(StreamClock * 5.3f) + FMath::FRandRange(-0.15f, 0.15f),
			0.f);
		const FVector Top = B.Origin + FVector(0.f, 0.f, B.BoxExtent.Z) + Sway;
		float FloorZ = B.Origin.Z - B.BoxExtent.Z;
		if (ItemDisplay->IsVisible())
		{
			// 打在菜上（菜頂往下一點，看起來是淋在菜身上）
			FloorZ = FMath::Max(FloorZ, ItemDisplay->Bounds.Origin.Z + ItemDisplay->Bounds.BoxExtent.Z * 0.5f);
		}

		UStaticMeshComponent* Comp = DebrisComponents[i];
		Comp->SetStaticMesh(Mesh);
		Comp->EmptyOverrideMaterials();
		if (UMaterialInterface* Mat = StreamMaterial ? StreamMaterial.Get() : DebrisMaterial.Get())
		{
			for (int32 m = 0; m < Comp->GetNumMaterials(); ++m)
			{
				Comp->SetMaterial(m, Mat);
			}
		}
		D.Velocity = FVector(0.f, 0.f, -StreamSpeed);
		D.Spin = FRotator::ZeroRotator;
		D.MaxLife = 2.f; // 打到東西就會換成水花
		D.Life = D.MaxLife;
		D.Scale = FVector(UNeilItemVisuals::GetFitScale(Mesh, StreamDropSize) * FMath::FRandRange(0.85f, 1.15f));
		D.FloorZ = FloorZ;
		D.Splat = 0.f;
		D.Stretch = StreamStretch;
		D.SpeedRef = FMath::Max(StreamSpeed * 3.f, 1.f);
		D.bStream = true;
		D.bSplash = false;
		Comp->SetWorldLocationAndRotation(Top, FRotator::ZeroRotator);
		Comp->SetWorldScale3D(D.Scale);
		Comp->SetVisibility(true);
		return;
	}
}

void AFoodProcessorStation::SpawnSplashDrop(const FVector& From, bool bDown)
{
	UStaticMesh* Mesh = StreamMesh ? StreamMesh.Get() : DebrisMesh.Get();
	if (!Mesh)
	{
		return;
	}
	for (int32 i = 0; i < DebrisComponents.Num(); ++i)
	{
		FDebris& D = Debris[i];
		if (D.Life > 0.f)
		{
			continue;
		}
		D = FDebris();
		const FVector Dir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
		FVector Start = From;
		if (bDown)
		{
			D.Velocity = Dir * FMath::FRandRange(0.f, 6.f) + FVector(0.f, 0.f, -FMath::FRandRange(15.f, 35.f));
		}
		else
		{
			// 卡通水花：往外甩成弧線
			D.Velocity = Dir * SplashSpeed * FMath::FRandRange(0.6f, 1.2f) + FVector(0.f, 0.f, SplashSpeed * FMath::FRandRange(0.4f, 0.9f));
			Start += Dir * FMath::FRandRange(1.5f, 3.5f);
		}
		UStaticMeshComponent* Comp = DebrisComponents[i];
		Comp->SetStaticMesh(Mesh);
		Comp->EmptyOverrideMaterials();
		if (UMaterialInterface* Mat = StreamMaterial ? StreamMaterial.Get() : DebrisMaterial.Get())
		{
			for (int32 m = 0; m < Comp->GetNumMaterials(); ++m)
			{
				Comp->SetMaterial(m, Mat);
			}
		}
		D.Spin = FRotator::ZeroRotator;
		D.MaxLife = FMath::FRandRange(0.45f, 0.7f);
		D.Life = D.MaxLife;
		D.Scale = FVector(UNeilItemVisuals::GetFitScale(Mesh, StreamDropSize) * FMath::FRandRange(0.6f, 1.1f) * (bDown ? 0.8f : 1.f));
		D.FloorZ = PoolSurface->IsVisible() ? PoolSurface->Bounds.Origin.Z : From.Z - 30.f;
		D.Splat = 0.f;
		D.Stretch = StreamStretch;
		D.SpeedRef = FMath::Max(SplashSpeed, 1.f);
		D.bStream = false;
		D.bSplash = true;
		Comp->SetWorldLocationAndRotation(Start, FRotator::ZeroRotator);
		Comp->SetWorldScale3D(D.Scale);
		Comp->SetVisibility(true);
		return;
	}
}

float AFoodProcessorStation::GetStreamContactZ() const
{
	if (ItemDisplay->IsVisible())
	{
		return ItemDisplay->Bounds.Origin.Z + ItemDisplay->Bounds.BoxExtent.Z - 1.f;
	}
	if (PoolSurface->GetStaticMesh())
	{
		return PoolSurface->Bounds.Origin.Z;
	}
	const USceneComponent* Parent = StreamSource ? StreamSource->GetAttachParent() : nullptr;
	const FVector Base = Parent ? Parent->GetComponentTransform().TransformPosition(StreamBaseRel) : GetActorLocation();
	return Base.Z - StreamBaseHalfLen;
}

void AFoodProcessorStation::UpdateStreamColumn(bool bOn)
{
	if (!StreamSource || !bStreamColumn)
	{
		return;
	}
	StreamSource->SetVisibility(bOn, true);
	PoolSurface->SetVisibility(bOn && PoolSurface->GetStaticMesh() != nullptr);
	if (!bOn || StreamBaseHalfLen <= KINDA_SMALL_NUMBER)
	{
		WaterCrown->SetVisibility(false);
		return;
	}
	const USceneComponent* Parent = StreamSource->GetAttachParent();
	const FVector Base = Parent ? Parent->GetComponentTransform().TransformPosition(StreamBaseRel) : GetActorLocation();
	const float TopZ = Base.Z + StreamBaseHalfLen;
	// 一開始從水龍頭長下來，之後一直接到菜頂
	const float Grow = FMath::Clamp(StreamClock / 0.15f, 0.f, 1.f);
	const float BottomZ = FMath::Lerp(TopZ, GetStreamContactZ(), Grow);
	const float Len = FMath::Max(TopZ - BottomZ, 0.5f);
	const float Wob = 1.f + StreamColumnWobble * FMath::Sin(StreamClock * 17.f) * (0.6f + 0.4f * FMath::Sin(StreamClock * 5.3f));
	StreamSource->SetRelativeScale3D(FVector(StreamBaseScale.X * Wob, StreamBaseScale.Y * Wob, StreamBaseScale.Z * Len / (2.f * StreamBaseHalfLen)));
	StreamSource->SetWorldLocation(FVector(Base.X, Base.Y, (TopZ + BottomZ) * 0.5f));

	// 水罩：水打在菜頂上包住一層，跟著水流抖
	const bool bCrown = Grow >= 1.f && ItemDisplay->IsVisible() && WaterCrown->GetStaticMesh() != nullptr;
	WaterCrown->SetVisibility(bCrown);
	if (bCrown)
	{
		WaterCrown->SetWorldLocation(FVector(Base.X, Base.Y, BottomZ));
		WaterCrown->SetRelativeScale3D(FVector(
			CrownBaseScale.X * (1.f + 0.12f * FMath::Sin(StreamClock * 23.f)),
			CrownBaseScale.Y * (1.f + 0.12f * FMath::Sin(StreamClock * 21.f + 0.7f)),
			CrownBaseScale.Z * (1.f + 0.2f * FMath::Sin(StreamClock * 19.f + 1.3f))));
	}
}

float AFoodProcessorStation::GetItemLift(float T) const
{
	if (!bFinalAction || bImpactDone || ItemLiftHeight <= 0.f || ActionAnimDuration <= 0.f)
	{
		return 0.f;
	}
	const float LiftFrac = FMath::Min(ItemLiftDuration / ActionAnimDuration, ImpactTime);
	const float Start = ImpactTime - LiftFrac;
	const float U = FMath::Clamp((T - Start) / FMath::Max(LiftFrac, KINDA_SMALL_NUMBER), 0.f, 1.f);
	return ItemLiftHeight * U * U * (3.f - 2.f * U);
}

int32 AFoodProcessorStation::GetStreamDropCount() const
{
	int32 Count = 0;
	for (const FDebris& D : Debris)
	{
		Count += (D.Life > 0.f && (D.bStream || D.bSplash)) ? 1 : 0;
	}
	return Count;
}

void AFoodProcessorStation::UpdateOverlayDuringAction(float T)
{
	const float U = ImpactTime > 0.f ? FMath::Clamp(T / ImpactTime, 0.f, 1.f) : 1.f;
	if (OverlayMID && ActionsRequired > 0)
	{
		// 髒污照動作進度慢慢沖掉，菜很快就濕
		ItemDirt = TargetDirt = 1.f - FMath::Lerp(ActionStartDone, ActionStartDone + 1.f / ActionsRequired, U);
		ItemWet = TargetWet = FMath::Max(ItemWet, FMath::Clamp(U * 3.f, 0.f, 1.f));
		ApplyOverlayParams();
	}
	if (bShowResultMeshAfterFirstAction && !bShowWetMesh && U >= 0.5f)
	{
		bShowWetMesh = true; // 洗到一半：換成帶水珠的模型
		RefreshItemDisplay();
	}
}

void AFoodProcessorStation::RefreshWhileVisibility()
{
	const ERestaurantItem Shown = FinishingItem != ERestaurantItem::None ? FinishingItem : InProgressItem;
	const FString Wanted = Shown == ERestaurantItem::None ? FString() : WhilePrefix + ItemKey(Shown);

	TArray<USceneComponent*> Components;
	GetComponents<USceneComponent>(Components);
	for (USceneComponent* Comp : Components)
	{
		for (const FName& Tag : Comp->ComponentTags)
		{
			const FString TagString = Tag.ToString();
			if (TagString.StartsWith(WhilePrefix))
			{
				Comp->SetVisibility(!Wanted.IsEmpty() && TagString == Wanted, true);
				break;
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
