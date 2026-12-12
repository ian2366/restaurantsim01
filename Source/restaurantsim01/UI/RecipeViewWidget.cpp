#include "UI/RecipeViewWidget.h"

#include "UI/RecipeBoardWidget.h"
#include "UI/RestaurantUIStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "RestaurantRecipeView"

namespace RecipeView
{
	constexpr float BarHeight = 160.f;            // 配方圖下面的按鈕列
	constexpr float ButtonWidth = 340.f;
	constexpr float ButtonHeight = 130.f;
	constexpr float ButtonRightMargin = 30.f;     // 按鈕右緣離畫面右緣
	constexpr float BarPaddingLeft = 40.f;
	constexpr float FillHeight = 10.f;

	constexpr int32 KeyHintFontSize = 36;         // 1.6 公尺外約 0.8°（跟牆上配方圖的食材名稱差不多）
	constexpr int32 ButtonFontSize = 52;
	constexpr int32 ButtonHintFontSize = 28;

	constexpr float OpenDuration = 0.2f;
}

const FVector2D URecipeViewWidget::DesignSize(URecipeBoardWidget::DesignSize.X, URecipeBoardWidget::DesignSize.Y + RecipeView::BarHeight);
const FVector2D URecipeViewWidget::CloseButtonSize(RecipeView::ButtonWidth, RecipeView::ButtonHeight);

FVector2D URecipeViewWidget::GetCloseButtonCenter()
{
	using namespace RecipeView;
	return FVector2D(DesignSize.X - ButtonRightMargin - ButtonWidth * 0.5f, URecipeBoardWidget::DesignSize.Y + BarHeight * 0.5f);
}

TSharedRef<SWidget> URecipeViewWidget::RebuildWidget()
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

void URecipeViewWidget::BuildWidgetTree()
{
	using namespace RecipeView;

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	// 按鈕列的底（整張畫面的深色底，配方圖疊在上半部）
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor(0.02f, 0.02f, 0.03f, 0.92f), 30.f,
		FLinearColor(1.f, 1.f, 1.f, 0.3f), 3.f));
	if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(Background))
	{
		BgSlot->SetPosition(FVector2D::ZeroVector);
		BgSlot->SetSize(DesignSize);
	}

	// 上半部：牆上那張配方圖（同一個 Widget 類別，內容讀 alex 的 URestaurantRecipeLibrary）
	URecipeBoardWidget* Board = WidgetTree->ConstructWidget<URecipeBoardWidget>(URecipeBoardWidget::StaticClass(), TEXT("Board"));
	if (UCanvasPanelSlot* BoardSlot = RootCanvas->AddChildToCanvas(Board))
	{
		BoardSlot->SetPosition(FVector2D::ZeroVector);
		BoardSlot->SetSize(URecipeBoardWidget::DesignSize);
	}

	// 左下：怎麼關
	UTextBlock* KeyHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("KeyHint"));
	FRestaurantUIStyle::StyleText(KeyHint, KeyHintFontSize, false);
	KeyHint->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
	KeyHint->SetText(LOCTEXT("KeyHint", "再按一次看配方鍵（右手選單鍵／R）收起來"));
	if (UCanvasPanelSlot* HintSlot = RootCanvas->AddChildToCanvas(KeyHint))
	{
		HintSlot->SetAutoSize(true);
		HintSlot->SetAlignment(FVector2D(0.f, 0.5f));
		HintSlot->SetPosition(FVector2D(BarPaddingLeft, GetCloseButtonCenter().Y));
	}

	// 右下：「關閉」按鈕（樣式跟暫停選單的按鈕一樣）
	CloseFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CloseFrame"));
	CloseFrame->SetPadding(FMargin(0.f));
	CloseFrame->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	if (UCanvasPanelSlot* FrameSlot = RootCanvas->AddChildToCanvas(CloseFrame))
	{
		FrameSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		FrameSlot->SetPosition(GetCloseButtonCenter());
		FrameSlot->SetSize(CloseButtonSize);
	}

	UOverlay* Content = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	CloseFrame->SetContent(Content);

	UVerticalBox* Labels = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UOverlaySlot* LabelsSlot = Content->AddChildToOverlay(Labels))
	{
		LabelsSlot->SetHorizontalAlignment(HAlign_Center);
		LabelsSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(Label, ButtonFontSize);
	Label->SetJustification(ETextJustify::Center);
	Label->SetText(LOCTEXT("Close", "關閉"));
	if (UVerticalBoxSlot* LabelSlot = Labels->AddChildToVerticalBox(Label))
	{
		LabelSlot->SetHorizontalAlignment(HAlign_Center);
	}

	CloseHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("CloseHint"));
	FRestaurantUIStyle::StyleText(CloseHint, ButtonHintFontSize, false);
	CloseHint->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
	CloseHint->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* HintSlot = Labels->AddChildToVerticalBox(CloseHint))
	{
		HintSlot->SetHorizontalAlignment(HAlign_Center);
		HintSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
	}

	// 底部進度條：看著時從左填到右
	CloseFill = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	CloseFill->SetHeightOverride(FillHeight);
	CloseFill->SetWidthOverride(0.f);
	CloseFillBar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	CloseFillBar->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::Highlight, FillHeight * 0.5f));
	CloseFill->SetContent(CloseFillBar);
	if (UOverlaySlot* FillSlot = Content->AddChildToOverlay(CloseFill))
	{
		FillSlot->SetHorizontalAlignment(HAlign_Left);
		FillSlot->SetVerticalAlignment(VAlign_Bottom);
		FillSlot->SetPadding(FMargin(12.f, 0.f, 12.f, 10.f));
	}

	ApplyButtonStyle();
}

void URecipeViewWidget::SetCloseHint(const FText& Hint)
{
	if (CloseHint && !Hint.EqualTo(CloseHint->GetText()))
	{
		CloseHint->SetText(Hint);
		bNeedsRedraw = true;
	}
}

void URecipeViewWidget::SetCloseState(bool bHovered, float Progress)
{
	Progress = bHovered ? FMath::Clamp(Progress, 0.f, 1.f) : 0.f;
	if (bHovered != bCloseHovered || !FMath::IsNearlyEqual(Progress, CloseProgress, 0.002f))
	{
		bCloseHovered = bHovered;
		CloseProgress = Progress;
		ApplyButtonStyle();
		bNeedsRedraw = true;
	}
}

void URecipeViewWidget::PlayOpen()
{
	bCloseHovered = false;
	CloseProgress = 0.f;
	OpenRemaining = RecipeView::OpenDuration;
	ApplyButtonStyle();
	bNeedsRedraw = true;
}

bool URecipeViewWidget::TickView(float DeltaSeconds)
{
	bool bAnimating = false;
	if (OpenRemaining > 0.f)
	{
		OpenRemaining = FMath::Max(OpenRemaining - DeltaSeconds, 0.f);
		bAnimating = true;
	}
	if (RootCanvas)
	{
		const float T = 1.f - OpenRemaining / RecipeView::OpenDuration;
		RootCanvas->SetRenderOpacity(T);
		const float Scale = FMath::Lerp(0.92f, 1.f, 1.f - FMath::Square(1.f - T));
		RootCanvas->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		RootCanvas->SetRenderScale(FVector2D(Scale, Scale));
	}
	const bool bRedraw = bNeedsRedraw || bAnimating;
	bNeedsRedraw = false;
	return bRedraw;
}

void URecipeViewWidget::ApplyButtonStyle()
{
	using namespace RecipeView;
	if (!CloseFrame || !CloseFill || !CloseFillBar)
	{
		return;
	}
	const FLinearColor Color = FRestaurantUIStyle::Highlight;
	const FLinearColor Fill = bCloseHovered ? FLinearColor(Color.R * 0.35f, Color.G * 0.35f, Color.B * 0.35f, 0.95f)
	                                        : FRestaurantUIStyle::SlotBackground;
	CloseFrame->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(Fill, 18.f, Color, bCloseHovered ? 6.f : 3.f));
	CloseFrame->SetRenderScale(FVector2D(bCloseHovered ? 1.06f : 1.f));

	const float FillWidth = (ButtonWidth - 24.f) * CloseProgress;
	CloseFill->SetWidthOverride(FillWidth);
	CloseFillBar->SetVisibility(FillWidth >= 1.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

#undef LOCTEXT_NAMESPACE
