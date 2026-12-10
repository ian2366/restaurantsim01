#include "UI/InventoryBarWidget.h"

#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantInventoryComponent.h"
#include "Systems/ItemNameLibrary.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

#define LOCTEXT_NAMESPACE "RestaurantInventoryBar"

namespace InventoryBar
{
	// 版面（像素）：上方「手上：xxx」，下方一排格子。格子位置用固定數字算，
	// GetSlotCenter() 和 ARestaurantHUDActor::GetInventorySlotWorldLocation() 也用同一組數字。
	constexpr float SlotSize = 104.f;
	constexpr float SlotGap = 12.f;
	constexpr float PadX = 18.f;
	constexpr float HeldAreaHeight = 50.f;   // 「手上：xxx」
	constexpr float RowTop = HeldAreaHeight; // 格子底板的上緣
	constexpr float RowPadY = 16.f;          // 底板上下留白（選取放大、彈跳時不會超出）
	constexpr float SlotTop = RowTop + RowPadY;
	constexpr float StripHeight = 8.f;

	constexpr int32 HeldFontSize = 26;
	constexpr int32 NumberFontSize = 16;
	constexpr int32 NameFontSize = 22;
	constexpr int32 LongNameFontSize = 17;  // 4 個字以上（例如「洗過的菜」）：一行放得下（格子內寬約 98 px）
	constexpr int32 NameWithIconFontSize = 17;

	constexpr float EmptyOpacity = 0.45f;
	constexpr float EmptySelectedOpacity = 0.75f;
	constexpr float SelectedOutline = 4.f;
}

FVector2D UInventoryBarWidget::ComputeDesignSize(int32 SlotCount)
{
	using namespace InventoryBar;
	const int32 Count = FMath::Max(SlotCount, 1);
	const float Width = PadX * 2.f + Count * SlotSize + (Count - 1) * SlotGap;
	const float Height = SlotTop + SlotSize + RowPadY;
	return FVector2D(Width, Height);
}

FVector2D UInventoryBarWidget::GetSlotCenter(int32 SlotIndex) const
{
	using namespace InventoryBar;
	return FVector2D(PadX + SlotIndex * (SlotSize + SlotGap) + SlotSize * 0.5f, SlotTop + SlotSize * 0.5f);
}

TSharedRef<SWidget> UInventoryBarWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		BuildWidgetTree();
	}
	return Super::RebuildWidget();
}

void UInventoryBarWidget::BuildWidgetTree()
{
	// RootCanvas（固定座標，方便算格子在世界中的位置）
	//  ├─ HeldPill（深色圓角底）→ HeldText：「手上：蛋炒飯」
	//  ├─ Background：格子底板
	//  └─ Slot 0..N-1：Frame（Border）→ Overlay [Icon、Name、Number、Strip]
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	HeldPill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HeldPill"));
	HeldPill->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::PanelBackground, 18.f));
	HeldPill->SetPadding(FMargin(16.f, 2.f, 16.f, 4.f));

	HeldText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HeldText"));
	FRestaurantUIStyle::StyleText(HeldText, InventoryBar::HeldFontSize);
	HeldText->SetJustification(ETextJustify::Center);
	HeldPill->SetContent(HeldText);
	if (UCanvasPanelSlot* HeldSlot = RootCanvas->AddChildToCanvas(HeldPill))
	{
		HeldSlot->SetAutoSize(true);
		HeldSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	}

	Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::PanelBackground, 14.f));
	RootCanvas->AddChildToCanvas(Background);

	RebuildSlots(DefaultSlotCount);
}

void UInventoryBarWidget::RebuildSlots(int32 Count)
{
	using namespace InventoryBar;
	if (!WidgetTree || !RootCanvas)
	{
		return;
	}

	for (FInventorySlotWidgets& Old : SlotWidgets)
	{
		if (Old.Frame)
		{
			Old.Frame->RemoveFromParent();
		}
	}
	SlotWidgets.Reset();

	Count = FMath::Max(Count, 1);
	const FVector2D Size = ComputeDesignSize(Count);

	if (UCanvasPanelSlot* HeldSlot = Cast<UCanvasPanelSlot>(HeldPill->Slot))
	{
		HeldSlot->SetPosition(FVector2D(Size.X * 0.5f, HeldAreaHeight * 0.5f - 2.f));
	}
	if (UCanvasPanelSlot* BackgroundSlot = Cast<UCanvasPanelSlot>(Background->Slot))
	{
		BackgroundSlot->SetPosition(FVector2D(0.f, RowTop));
		BackgroundSlot->SetSize(FVector2D(Size.X, Size.Y - RowTop));
		BackgroundSlot->SetZOrder(0);
	}

	for (int32 Index = 0; Index < Count; ++Index)
	{
		FInventorySlotWidgets Widgets;

		Widgets.Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Widgets.Frame->SetPadding(FMargin(0.f));
		Widgets.Frame->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		if (UCanvasPanelSlot* FrameSlot = RootCanvas->AddChildToCanvas(Widgets.Frame))
		{
			FrameSlot->SetPosition(FVector2D(PadX + Index * (SlotSize + SlotGap), SlotTop));
			FrameSlot->SetSize(FVector2D(SlotSize, SlotSize));
			FrameSlot->SetZOrder(1);
		}

		UOverlay* Content = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Widgets.Frame->SetContent(Content);

		// 圖示（FRestaurantUIStyle::FindItemIcon 找得到才顯示）
		Widgets.Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Widgets.Icon->SetDesiredSizeOverride(FVector2D(52.f, 52.f)); // 下面要留位置給名稱（17 號字）
		Widgets.Icon->SetVisibility(ESlateVisibility::Collapsed);
		if (UOverlaySlot* IconSlot = Content->AddChildToOverlay(Widgets.Icon))
		{
			IconSlot->SetHorizontalAlignment(HAlign_Center);
			IconSlot->SetVerticalAlignment(VAlign_Top);
			IconSlot->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		}

		// 名稱
		Widgets.Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(Widgets.Name, NameFontSize);
		Widgets.Name->SetJustification(ETextJustify::Center);
		Widgets.Name->SetAutoWrapText(true);
		if (UOverlaySlot* NameSlot = Content->AddChildToOverlay(Widgets.Name))
		{
			NameSlot->SetHorizontalAlignment(HAlign_Fill);
			NameSlot->SetVerticalAlignment(VAlign_Center);
			NameSlot->SetPadding(FMargin(3.f, 22.f, 3.f, StripHeight + 4.f)); // 上面留給編號，不會重疊
		}

		// 編號（左上角）
		Widgets.Number = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(Widgets.Number, NumberFontSize);
		Widgets.Number->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
		Widgets.Number->SetText(FText::AsNumber(Index + 1));
		if (UOverlaySlot* NumberSlot = Content->AddChildToOverlay(Widgets.Number))
		{
			NumberSlot->SetHorizontalAlignment(HAlign_Left);
			NumberSlot->SetVerticalAlignment(VAlign_Top);
			NumberSlot->SetPadding(FMargin(8.f, 4.f, 0.f, 0.f));
		}

		// 類別顏色條（底部）
		USizeBox* StripSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		StripSize->SetHeightOverride(StripHeight);
		Widgets.Strip = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		StripSize->SetContent(Widgets.Strip);
		if (UOverlaySlot* StripSlot = Content->AddChildToOverlay(StripSize))
		{
			StripSlot->SetHorizontalAlignment(HAlign_Fill);
			StripSlot->SetVerticalAlignment(VAlign_Bottom);
			StripSlot->SetPadding(FMargin(8.f, 0.f, 8.f, 6.f));
		}

		SlotWidgets.Add(Widgets);
	}

	for (int32 Index = 0; Index < SlotWidgets.Num(); ++Index)
	{
		RefreshSlot(Index, false);
	}
	RefreshSelection();
	RefreshHeldText();
}

void UInventoryBarWidget::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

bool UInventoryBarWidget::TryBindInventory()
{
	if (bManualBinding)
	{
		return BoundInventory.IsValid();
	}

	APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	URestaurantInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<URestaurantInventoryComponent>() : nullptr;
	if (Inventory == BoundInventory.Get())
	{
		return Inventory != nullptr;
	}

	Unbind();
	if (!Inventory)
	{
		return false;
	}

	BindInventory(Inventory);
	return true;
}

void UInventoryBarWidget::BindInventoryForTest(URestaurantInventoryComponent* Inventory)
{
	Unbind();
	bManualBinding = true;
	if (Inventory)
	{
		BindInventory(Inventory);
	}
}

void UInventoryBarWidget::BindInventory(URestaurantInventoryComponent* Inventory)
{
	check(Inventory);
	BoundInventory = Inventory;
	Inventory->OnInventoryChanged.AddUniqueDynamic(this, &UInventoryBarWidget::HandleInventoryChanged);
	Inventory->OnSelectedSlotChanged.AddUniqueDynamic(this, &UInventoryBarWidget::HandleSelectedSlotChanged);
	SelectedSlot = Inventory->GetSelectedSlot();
	PendingFlyouts.Reset();
	for (FInventorySlotWidgets& Widgets : SlotWidgets)
	{
		Widgets.WaitingItem = ERestaurantItem::None; // 換了物品欄：之前等的都不算了
	}
	RefreshAll(false);

	UE_LOG(LogRestaurantUI, Log, TEXT("Inventory: bound to %s.%s, %d slots, selected slot %d"),
		*GetNameSafe(Inventory->GetOwner()), *Inventory->GetName(), SlotWidgets.Num(), SelectedSlot + 1);
}

void UInventoryBarWidget::Unbind()
{
	if (URestaurantInventoryComponent* Inventory = BoundInventory.Get())
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &UInventoryBarWidget::HandleInventoryChanged);
		Inventory->OnSelectedSlotChanged.RemoveDynamic(this, &UInventoryBarWidget::HandleSelectedSlotChanged);
	}
	BoundInventory.Reset();
}

bool UInventoryBarWidget::TickHUD(float DeltaSeconds)
{
	TryBindInventory();
	TickFlyoutWaits(DeltaSeconds);

	bool bAnimating = false;
	for (int32 Index = 0; Index < SlotWidgets.Num(); ++Index)
	{
		FInventorySlotWidgets& Widgets = SlotWidgets[Index];
		if (Widgets.PopRemaining > 0.f)
		{
			Widgets.PopRemaining = FMath::Max(Widgets.PopRemaining - DeltaSeconds, 0.f);
			ApplySlotTransform(Index);
			bAnimating = true; // 最後一幀（剛好歸零）也要畫，才會回到原本大小
		}
	}

	const bool bRedraw = bNeedsRedraw || bAnimating;
	bNeedsRedraw = false;
	return bRedraw;
}

void UInventoryBarWidget::HandleInventoryChanged()
{
	RefreshAll(true);
}

void UInventoryBarWidget::HandleSelectedSlotChanged(int32 NewSelectedSlot)
{
	SelectedSlot = NewSelectedSlot;
	RefreshSelection();
	RefreshHeldText();
	UE_LOG(LogRestaurantUI, Log, TEXT("Inventory: selected slot %d (%s)"), SelectedSlot + 1,
		BoundInventory.IsValid() ? *UItemNameLibrary::GetItemCodeName(BoundInventory->GetItemAt(SelectedSlot)) : TEXT("-"));
}

void UInventoryBarWidget::RefreshAll(bool bPopChanged)
{
	URestaurantInventoryComponent* Inventory = BoundInventory.Get();
	if (Inventory)
	{
		const int32 Count = FMath::Max(Inventory->SlotCount, Inventory->GetSlots().Num());
		if (Count != SlotWidgets.Num())
		{
			RebuildSlots(Count); // 格數不同（例如 alex 改了 SlotCount）就重建
		}
		SelectedSlot = Inventory->GetSelectedSlot();
	}

	for (int32 Index = 0; Index < SlotWidgets.Num(); ++Index)
	{
		RefreshSlot(Index, bPopChanged);
	}
	RefreshSelection();
	RefreshHeldText();
}

void UInventoryBarWidget::RefreshSlot(int32 SlotIndex, bool bPopIfChanged)
{
	using namespace InventoryBar;
	if (!SlotWidgets.IsValidIndex(SlotIndex))
	{
		return;
	}

	FInventorySlotWidgets& Widgets = SlotWidgets[SlotIndex];
	const ERestaurantItem Item = BoundInventory.IsValid() ? BoundInventory->GetItemAt(SlotIndex) : ERestaurantItem::None;

	if (Widgets.WaitingItem != ERestaurantItem::None)
	{
		if (Item == Widgets.WaitingItem)
		{
			return; // 還在飛：先維持原本的樣子
		}
		// 等的時候這格又變了（例如被拿去用掉）：不等了，直接顯示現在的內容
		Widgets.WaitingItem = ERestaurantItem::None;
		Widgets.WaitRemaining = 0.f;
	}

	const bool bChanged = Item != Widgets.Item;

	// 先說了「會飛過來」的東西放進來了：等它飛到再換
	if (bChanged && bPopIfChanged && Item != ERestaurantItem::None)
	{
		const int32 PendingIndex = PendingFlyouts.IndexOfByPredicate([Item](const FPendingFlyout& Pending) { return Pending.Item == Item; });
		if (PendingIndex != INDEX_NONE)
		{
			Widgets.WaitingItem = Item;
			Widgets.WaitRemaining = PendingFlyouts[PendingIndex].Remaining;
			PendingFlyouts.RemoveAt(PendingIndex);
			UE_LOG(LogRestaurantUI, Log, TEXT("Inventory: slot %d waits for %s to fly in"), SlotIndex + 1, *UItemNameLibrary::GetItemCodeName(Item));
			return;
		}
	}

	if (bChanged)
	{
		Widgets.PrevItem = Widgets.Item;
		Widgets.ChangedFrame = GFrameCounter;
	}
	if (bChanged && bPopIfChanged)
	{
		UE_LOG(LogRestaurantUI, Log, TEXT("Inventory: slot %d %s -> %s"), SlotIndex + 1,
			*UItemNameLibrary::GetItemCodeName(Widgets.Item), *UItemNameLibrary::GetItemCodeName(Item));
		Widgets.PopRemaining = PopDuration;
	}
	Widgets.Item = Item;
	ApplySlotContent(SlotIndex);
}

void UInventoryBarWidget::ApplySlotContent(int32 SlotIndex)
{
	using namespace InventoryBar;
	if (!SlotWidgets.IsValidIndex(SlotIndex))
	{
		return;
	}

	FInventorySlotWidgets& Widgets = SlotWidgets[SlotIndex];
	const ERestaurantItem Item = Widgets.Item;
	const bool bEmpty = Item == ERestaurantItem::None;
	const FText DisplayName = bEmpty ? FText::GetEmpty() : UItemNameLibrary::GetItemDisplayName(Item);
	const bool bLongName = DisplayName.ToString().Len() >= 4;
	Widgets.Name->SetText(DisplayName);
	Widgets.Strip->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::GetItemCategoryColor(Item), 3.f));
	Widgets.Strip->SetVisibility(bEmpty ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);

	UTexture2D* Icon = bEmpty ? nullptr : FRestaurantUIStyle::FindItemIcon(Item);
	if (Icon)
	{
		Widgets.Icon->SetBrushFromTexture(Icon);
		Widgets.Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		Widgets.Name->SetFont(FRestaurantUIStyle::GetFont(NameWithIconFontSize, true));
		if (UOverlaySlot* NameSlot = Cast<UOverlaySlot>(Widgets.Name->Slot))
		{
			NameSlot->SetVerticalAlignment(VAlign_Bottom);
		}
	}
	else
	{
		Widgets.Icon->SetVisibility(ESlateVisibility::Collapsed);
		Widgets.Name->SetFont(FRestaurantUIStyle::GetFont(bLongName ? LongNameFontSize : NameFontSize, true));
		if (UOverlaySlot* NameSlot = Cast<UOverlaySlot>(Widgets.Name->Slot))
		{
			NameSlot->SetVerticalAlignment(VAlign_Center);
		}
	}

	bNeedsRedraw = true;
}

void UInventoryBarWidget::RefreshSelection()
{
	using namespace InventoryBar;
	for (int32 Index = 0; Index < SlotWidgets.Num(); ++Index)
	{
		FInventorySlotWidgets& Widgets = SlotWidgets[Index];
		const bool bSelected = Index == SelectedSlot;
		const bool bEmpty = Widgets.Item == ERestaurantItem::None;

		Widgets.Frame->SetBrush(bSelected
			? FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::SlotBackground, 10.f, FRestaurantUIStyle::Highlight, SelectedOutline)
			: FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::SlotBackground, 10.f));
		Widgets.Frame->SetRenderOpacity(bEmpty ? (bSelected ? EmptySelectedOpacity : EmptyOpacity) : 1.f);
		Widgets.Number->SetColorAndOpacity(FSlateColor(bSelected ? FRestaurantUIStyle::Highlight : FRestaurantUIStyle::TextDim));

		if (UCanvasPanelSlot* FrameSlot = Cast<UCanvasPanelSlot>(Widgets.Frame->Slot))
		{
			FrameSlot->SetZOrder(bSelected ? 2 : 1); // 放大的格子畫在旁邊格子上面
		}
		ApplySlotTransform(Index);
	}
	bNeedsRedraw = true;
}

void UInventoryBarWidget::RefreshHeldText()
{
	if (!HeldText)
	{
		return;
	}

	// 跟格子畫面一致：東西還在飛的時候，「手上」也先顯示原本的
	const ERestaurantItem Held = SlotWidgets.IsValidIndex(SelectedSlot) ? SlotWidgets[SelectedSlot].Item
		: (BoundInventory.IsValid() ? BoundInventory->GetItemAt(SelectedSlot) : ERestaurantItem::None);
	HeldText->SetText(Held == ERestaurantItem::None
		? LOCTEXT("HeldNothing", "手上：（空）")
		: FText::Format(LOCTEXT("HeldItem", "手上：{0}"), UItemNameLibrary::GetItemDisplayName(Held)));
	HeldText->SetColorAndOpacity(FSlateColor(Held == ERestaurantItem::None ? FRestaurantUIStyle::TextDim : FRestaurantUIStyle::TextPrimary));
	bNeedsRedraw = true;
}

void UInventoryBarWidget::ApplySlotTransform(int32 SlotIndex)
{
	if (!SlotWidgets.IsValidIndex(SlotIndex))
	{
		return;
	}

	FInventorySlotWidgets& Widgets = SlotWidgets[SlotIndex];
	const float Base = SlotIndex == SelectedSlot ? SelectedScale : 1.f;
	const float T = PopDuration > 0.f ? 1.f - Widgets.PopRemaining / PopDuration : 1.f; // 0 → 1
	const float Pop = Widgets.PopRemaining > 0.f ? PopScale * FMath::Sin(PI * T) : 0.f;
	const float Scale = Base * (1.f + Pop);
	Widgets.Frame->SetRenderScale(FVector2D(Scale, Scale));
}

// ---- 等「飛進物品欄」的動畫 ----

void UInventoryBarWidget::ExpectItemFlyout(ERestaurantItem Item, float MaxWaitSeconds)
{
	if (Item == ERestaurantItem::None)
	{
		return;
	}
	MaxWaitSeconds = FMath::Max(MaxWaitSeconds, 0.f);

	// 物品欄在這一幀已經先更新了（冰箱：AddItem 之後才生成飛入動畫）→ 退回原本的樣子，等它飛到
	for (int32 Index = 0; Index < SlotWidgets.Num(); ++Index)
	{
		FInventorySlotWidgets& Widgets = SlotWidgets[Index];
		if (Widgets.WaitingItem == ERestaurantItem::None && Widgets.Item == Item
			&& Widgets.PrevItem != Item && Widgets.ChangedFrame == GFrameCounter)
		{
			Widgets.WaitingItem = Item;
			Widgets.WaitRemaining = MaxWaitSeconds;
			Widgets.Item = Widgets.PrevItem;
			Widgets.PopRemaining = 0.f;
			ApplySlotContent(Index);
			RefreshSelection(); // 空格變淡、恢復原本大小
			RefreshHeldText();
			UE_LOG(LogRestaurantUI, Log, TEXT("Inventory: slot %d waits for %s to fly in"), Index + 1, *UItemNameLibrary::GetItemCodeName(Item));
			return;
		}
	}

	// 物品欄之後才會放進來（砧板：呼叫的人收到回傳值才放進去、咖啡機：倒完才飛）
	PendingFlyouts.Add({ Item, MaxWaitSeconds });
}

void UInventoryBarWidget::NotifyItemFlyoutLanded(ERestaurantItem Item)
{
	if (Item == ERestaurantItem::None)
	{
		return;
	}
	for (int32 Index = 0; Index < SlotWidgets.Num(); ++Index)
	{
		if (SlotWidgets[Index].WaitingItem == Item)
		{
			StopWaiting(Index);
			return;
		}
	}
	// 沒有格子在等（例如物品欄滿了沒放進去）：把對應的「會飛過來」取消
	const int32 PendingIndex = PendingFlyouts.IndexOfByPredicate([Item](const FPendingFlyout& Pending) { return Pending.Item == Item; });
	if (PendingIndex != INDEX_NONE)
	{
		PendingFlyouts.RemoveAt(PendingIndex);
	}
}

void UInventoryBarWidget::StopWaiting(int32 SlotIndex)
{
	if (!SlotWidgets.IsValidIndex(SlotIndex))
	{
		return;
	}
	SlotWidgets[SlotIndex].WaitingItem = ERestaurantItem::None;
	SlotWidgets[SlotIndex].WaitRemaining = 0.f;
	RefreshSlot(SlotIndex, true);
	RefreshSelection();
	RefreshHeldText();
}

void UInventoryBarWidget::TickFlyoutWaits(float DeltaSeconds)
{
	// 暫停中飛入動畫也停住，所以不計時
	const UWorld* World = GetWorld();
	if (World && World->IsPaused())
	{
		return;
	}

	for (int32 Index = PendingFlyouts.Num() - 1; Index >= 0; --Index)
	{
		PendingFlyouts[Index].Remaining -= DeltaSeconds;
		if (PendingFlyouts[Index].Remaining <= 0.f)
		{
			PendingFlyouts.RemoveAt(Index);
		}
	}
	for (int32 Index = 0; Index < SlotWidgets.Num(); ++Index)
	{
		FInventorySlotWidgets& Widgets = SlotWidgets[Index];
		if (Widgets.WaitingItem != ERestaurantItem::None)
		{
			Widgets.WaitRemaining -= DeltaSeconds;
			if (Widgets.WaitRemaining <= 0.f)
			{
				UE_LOG(LogRestaurantUI, Log, TEXT("Inventory: slot %d stopped waiting for %s (no landing notice)"), Index + 1,
					*UItemNameLibrary::GetItemCodeName(Widgets.WaitingItem));
				StopWaiting(Index);
			}
		}
	}
}

ERestaurantItem UInventoryBarWidget::GetDisplayedItem(int32 SlotIndex) const
{
	return SlotWidgets.IsValidIndex(SlotIndex) ? SlotWidgets[SlotIndex].Item : ERestaurantItem::None;
}

bool UInventoryBarWidget::IsSlotWaitingForFlyout(int32 SlotIndex) const
{
	return SlotWidgets.IsValidIndex(SlotIndex) && SlotWidgets[SlotIndex].WaitingItem != ERestaurantItem::None;
}

bool UInventoryBarWidget::IsSlotPopping(int32 SlotIndex) const
{
	return SlotWidgets.IsValidIndex(SlotIndex) && SlotWidgets[SlotIndex].PopRemaining > 0.f;
}

#undef LOCTEXT_NAMESPACE
