#include "UI/OrderCardWidget.h"

#include "UI/RestaurantUIStyle.h"
#include "Systems/Customer.h"
#include "Systems/ItemNameLibrary.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "RestaurantOrderCard"

namespace OrderCard
{
	constexpr float CardWidth = 400.f;
	constexpr float CardPadding = 18.f;
	constexpr float IconSize = 56.f;
	constexpr float BarHeight = 16.f;
	constexpr float BarWidth = CardWidth - CardPadding * 2.f;
	constexpr int32 TitleFontSize = 24;
	constexpr int32 NameFontSize = 30;
	constexpr int32 StatusFontSize = 22;
	constexpr int32 PatienceFontSize = 22;
	constexpr float OpenStartScale = 0.6f;
}

const FVector2D UOrderCardWidget::DesignSize(OrderCard::CardWidth, 320.f);

TSharedRef<SWidget> UOrderCardWidget::RebuildWidget()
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

void UOrderCardWidget::BuildWidgetTree()
{
	using namespace OrderCard;

	// RootCanvas
	//  └─ Card（深色圓角，貼齊底部中央，大小跟著內容）
	//      └─ VerticalBox
	//          ├─ TitleText「N 號桌」
	//          ├─ DishRow   [圖示] 菜名      狀態
	//          ├─ CoffeeRow [圖示] 咖啡      狀態
	//          └─ 耐心：Overlay（底條 + 填色條）、PatienceText
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Card"));
	Card->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::PanelBackground, 18.f,
		FLinearColor(1.f, 1.f, 1.f, 0.25f), 2.f));
	Card->SetPadding(FMargin(CardPadding, CardPadding - 6.f, CardPadding, CardPadding));
	Card->SetRenderTransformPivot(FVector2D(0.5f, 1.f)); // 從底部（客人頭上）彈出來
	if (UCanvasPanelSlot* CardSlot = RootCanvas->AddChildToCanvas(Card))
	{
		CardSlot->SetAnchors(FAnchors(0.5f, 1.f));
		CardSlot->SetAlignment(FVector2D(0.5f, 1.f));
		CardSlot->SetAutoSize(true);
		CardSlot->SetPosition(FVector2D::ZeroVector);
	}

	USizeBox* WidthBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	WidthBox->SetWidthOverride(BarWidth);
	Card->SetContent(WidthBox);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	WidthBox->SetContent(Column);

	TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleText"));
	FRestaurantUIStyle::StyleText(TitleText, TitleFontSize);
	TitleText->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
	if (UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(TitleText))
	{
		TitleSlot->SetPadding(FMargin(2.f, 0.f, 0.f, 4.f));
	}

	BuildRow(Column, DishRow);
	BuildRow(Column, CoffeeRow);

	// 耐心條
	UOverlay* Bar = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	if (UVerticalBoxSlot* BarSlot = Column->AddChildToVerticalBox(Bar))
	{
		BarSlot->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	}
	{
		USizeBox* TrackBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		TrackBox->SetWidthOverride(BarWidth);
		TrackBox->SetHeightOverride(BarHeight);
		UBorder* Track = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Track->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::BarBackground, BarHeight * 0.5f));
		TrackBox->SetContent(Track);
		Bar->AddChildToOverlay(TrackBox);

		PatienceFillBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		PatienceFillBox->SetWidthOverride(BarWidth);
		PatienceFillBox->SetHeightOverride(BarHeight);
		PatienceFill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		PatienceFill->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor::White, BarHeight * 0.5f));
		PatienceFillBox->SetContent(PatienceFill);
		if (UOverlaySlot* FillSlot = Bar->AddChildToOverlay(PatienceFillBox))
		{
			FillSlot->SetHorizontalAlignment(HAlign_Left);
		}
	}

	PatienceText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PatienceText"));
	FRestaurantUIStyle::StyleText(PatienceText, PatienceFontSize, false);
	if (UVerticalBoxSlot* PatienceSlot = Column->AddChildToVerticalBox(PatienceText))
	{
		PatienceSlot->SetHorizontalAlignment(HAlign_Right);
		PatienceSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
	}

	RefreshContent(true);
	ApplyOpenScale();
}

void UOrderCardWidget::BuildRow(UVerticalBox* Parent, FRowWidgets& Row)
{
	using namespace OrderCard;

	Row.Box = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(Row.Box))
	{
		RowSlot->SetPadding(FMargin(0.f, 3.f));
	}

	// 圖示固定佔一格（沒有圖示時也留位置，菜名才會對齊）
	USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconBox->SetWidthOverride(IconSize);
	IconBox->SetHeightOverride(IconSize);
	Row.Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	IconBox->SetContent(Row.Icon);
	if (UHorizontalBoxSlot* IconSlot = Row.Box->AddChildToHorizontalBox(IconBox))
	{
		IconSlot->SetVerticalAlignment(VAlign_Center);
		IconSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	Row.Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(Row.Name, NameFontSize);
	if (UHorizontalBoxSlot* NameSlot = Row.Box->AddChildToHorizontalBox(Row.Name))
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	Row.Status = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(Row.Status, StatusFontSize);
	if (UHorizontalBoxSlot* StatusSlot = Row.Box->AddChildToHorizontalBox(Row.Status))
	{
		StatusSlot->SetVerticalAlignment(VAlign_Center);
		StatusSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	}
}

void UOrderCardWidget::SetCustomer(ACustomer* InCustomer)
{
	Customer = InCustomer;
	RefreshContent(true);
}

void UOrderCardWidget::PlayOpen()
{
	OpenRemaining = OpenDuration;
	RefreshContent(true);
	ApplyOpenScale();
}

bool UOrderCardWidget::TickCard(float DeltaSeconds)
{
	bool bAnimating = false;
	if (OpenRemaining > 0.f)
	{
		OpenRemaining = FMath::Max(OpenRemaining - DeltaSeconds, 0.f);
		ApplyOpenScale();
		bAnimating = true; // 歸零那一幀也要畫，才會停在原本大小
	}
	const bool bChanged = RefreshContent(false);
	return bAnimating || bChanged;
}

void UOrderCardWidget::ApplyOpenScale()
{
	if (!Card)
	{
		return;
	}
	// 0.6 → 1.05 → 1（ease out，最後稍微回彈）
	const float T = OpenDuration > 0.f ? 1.f - OpenRemaining / OpenDuration : 1.f;
	const float Eased = 1.f - FMath::Square(1.f - T);
	const float Overshoot = 0.05f * FMath::Sin(PI * T);
	const float Scale = FMath::Lerp(OrderCard::OpenStartScale, 1.f, Eased) + Overshoot;
	Card->SetRenderScale(FVector2D(Scale, Scale));
	Card->SetRenderOpacity(FMath::Clamp(T * 2.f, 0.f, 1.f));
}

void UOrderCardWidget::ApplyRow(FRowWidgets& Row, ERestaurantItem Item, bool bVisible, bool bDelivered)
{
	if (!Row.Box)
	{
		return;
	}
	Row.Box->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bVisible)
	{
		return;
	}

	UTexture2D* Icon = FRestaurantUIStyle::FindItemIcon(Item);
	if (Icon)
	{
		Row.Icon->SetBrushFromTexture(Icon, false);
		Row.Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		Row.Icon->SetVisibility(ESlateVisibility::Hidden);
	}
	Row.Icon->SetRenderOpacity(bDelivered ? 0.45f : 1.f);

	Row.Name->SetText(UItemNameLibrary::GetItemDisplayName(Item));
	Row.Name->SetColorAndOpacity(FSlateColor(bDelivered ? FRestaurantUIStyle::TextDim : FRestaurantUIStyle::TextPrimary));

	Row.Status->SetText(bDelivered ? LOCTEXT("Delivered", "已送達") : LOCTEXT("Waiting", "等待中"));
	Row.Status->SetColorAndOpacity(FSlateColor(bDelivered ? FRestaurantUIStyle::Good : FRestaurantUIStyle::Warning));
}

bool UOrderCardWidget::RefreshContent(bool bForce)
{
	if (!TitleText)
	{
		return false;
	}

	ACustomer* C = Customer.Get();
	const int32 Table = C ? C->GetTableNumber() : 0;
	const ERestaurantItem Dish = C ? C->GetOrderedDish() : ERestaurantItem::None;
	const bool bWantsCoffee = C && C->WantsCoffee();
	const bool bDishDelivered = C && C->IsDishDelivered();
	const bool bCoffeeDelivered = C && C->IsCoffeeDelivered();
	const float Remaining = C ? C->GetRemainingPatience() : 0.f;
	const float Ratio = C ? FMath::Clamp(C->GetPatienceRatio(), 0.f, 1.f) : 0.f;
	const uint8 Mood = C ? static_cast<uint8>(C->GetMood()) : 0;
	const int32 Seconds = FMath::CeilToInt(Remaining);

	bool bChanged = bForce;

	if (bForce || Table != LastTable)
	{
		TitleText->SetText(Table > 0
			? FText::Format(LOCTEXT("Table", "{0} 號桌"), FText::AsNumber(Table))
			: LOCTEXT("NoTable", "點單"));
		LastTable = Table;
		bChanged = true;
	}

	if (bForce || Dish != LastDish || bWantsCoffee != bLastWantsCoffee
		|| bDishDelivered != bLastDishDelivered || bCoffeeDelivered != bLastCoffeeDelivered)
	{
		ApplyRow(DishRow, Dish, Dish != ERestaurantItem::None, bDishDelivered);
		ApplyRow(CoffeeRow, ERestaurantItem::Coffee, bWantsCoffee, bCoffeeDelivered);
		if (!bForce && (bDishDelivered != bLastDishDelivered || bCoffeeDelivered != bLastCoffeeDelivered))
		{
			UE_LOG(LogRestaurantUI, Log, TEXT("OrderCard: table %d dish delivered %d, coffee delivered %d"),
				Table, bDishDelivered ? 1 : 0, bCoffeeDelivered ? 1 : 0);
		}
		LastDish = Dish;
		bLastWantsCoffee = bWantsCoffee;
		bLastDishDelivered = bDishDelivered;
		bLastCoffeeDelivered = bCoffeeDelivered;
		bChanged = true;
	}

	// 耐心條：比例變動超過約半個像素才重畫
	if (bForce || FMath::Abs(Ratio - LastRatio) * OrderCard::BarWidth >= 0.5f || Mood != LastMood)
	{
		PatienceFillBox->SetWidthOverride(FMath::Max(OrderCard::BarWidth * Ratio, Ratio > 0.f ? OrderCard::BarHeight : 0.f));
		PatienceFill->SetVisibility(Ratio > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

		const ECustomerMood MoodEnum = static_cast<ECustomerMood>(Mood);
		const FLinearColor Color = MoodEnum == ECustomerMood::Green ? FRestaurantUIStyle::Good
			: MoodEnum == ECustomerMood::Yellow ? FRestaurantUIStyle::Warning
			: FRestaurantUIStyle::Danger;
		PatienceFill->SetBrushColor(Color);

		LastRatio = Ratio;
		LastMood = Mood;
		bChanged = true;
	}

	if (bForce || Seconds != LastSeconds)
	{
		PatienceText->SetText(FText::Format(LOCTEXT("Patience", "耐心 剩 {0} 秒"), FText::AsNumber(FMath::Max(Seconds, 0))));
		LastSeconds = Seconds;
		bChanged = true;
	}

	return bChanged;
}

#undef LOCTEXT_NAMESPACE
