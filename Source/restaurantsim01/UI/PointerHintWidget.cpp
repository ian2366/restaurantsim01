#include "UI/PointerHintWidget.h"

#include "UI/RestaurantUIStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "RestaurantPointerHint"

namespace PointerHint
{
	constexpr int32 TextFontSize = 28;
	constexpr int32 BadgeFontSize = 22;
}

// 寬一點，放得下最長的說明（例如「要拿打掃用具才能清」）；實際的底框跟著文字大小
const FVector2D UPointerHintWidget::DesignSize(640.f, 76.f);

TSharedRef<SWidget> UPointerHintWidget::RebuildWidget()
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

void UPointerHintWidget::BuildWidgetTree()
{
	using namespace PointerHint;

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = Canvas;

	// 底框跟著文字長短，置中
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
	Frame->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor(0.02f, 0.02f, 0.03f, 0.9f), 16.f,
		FLinearColor(1.f, 1.f, 1.f, 0.25f), 2.f));
	Frame->SetPadding(FMargin(14.f, 6.f, 16.f, 6.f));
	if (UCanvasPanelSlot* FrameSlot = Canvas->AddChildToCanvas(Frame))
	{
		FrameSlot->SetAutoSize(true);
		FrameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		FrameSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		FrameSlot->SetPosition(FVector2D::ZeroVector);
	}

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Frame->SetContent(Row);

	Badge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Badge"));
	Badge->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::Highlight, 8.f));
	Badge->SetPadding(FMargin(8.f, 1.f, 8.f, 2.f));
	UTextBlock* BadgeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(BadgeText, BadgeFontSize);
	BadgeText->SetText(LOCTEXT("Trigger", "扳機"));
	BadgeText->SetColorAndOpacity(FSlateColor(FLinearColor(0.05f, 0.05f, 0.05f, 1.f)));
	Badge->SetContent(BadgeText);
	if (UHorizontalBoxSlot* BadgeSlot = Row->AddChildToHorizontalBox(Badge))
	{
		BadgeSlot->SetVerticalAlignment(VAlign_Center);
		BadgeSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	}

	HintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(HintText, TextFontSize);
	if (UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(HintText))
	{
		TextSlot->SetVerticalAlignment(VAlign_Center);
	}

	bHasHint = false;
}

bool UPointerHintWidget::SetHint(const FText& Text, bool bCanInteract)
{
	if (!HintText || !Badge)
	{
		return false;
	}
	if (bHasHint && bCanInteract == bCurrentCanInteract && Text.EqualTo(CurrentText))
	{
		return false;
	}
	bHasHint = true;
	CurrentText = Text;
	bCurrentCanInteract = bCanInteract;

	HintText->SetText(Text);
	HintText->SetColorAndOpacity(FSlateColor(bCanInteract ? FRestaurantUIStyle::TextPrimary : FRestaurantUIStyle::Warning));
	Badge->SetVisibility(bCanInteract ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	return true;
}

#undef LOCTEXT_NAMESPACE
