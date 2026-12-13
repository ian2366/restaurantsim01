#include "UI/PauseMenuWidget.h"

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

#define LOCTEXT_NAMESPACE "RestaurantPauseMenu"

namespace PauseMenu
{
	constexpr float Width = 780.f;
	constexpr float Height = 470.f;
	constexpr float ButtonWidth = 214.f;
	constexpr float ButtonHeight = 140.f;
	constexpr float ButtonGap = 24.f;
	constexpr float ButtonTop = 290.f;   // 按鈕上緣
	constexpr float FillHeight = 10.f;

	constexpr int32 TitleFontSize = 46;
	constexpr int32 InfoFontSize = 28;
	constexpr int32 HintFontSize = 22;
	constexpr int32 ButtonFontSize = 36;
	constexpr int32 ButtonHintFontSize = 20;

	constexpr float OpenDuration = 0.2f;

	FLinearColor ButtonColor(int32 Index)
	{
		switch (Index)
		{
		case 0:  return FRestaurantUIStyle::Good;    // 繼續
		case 1:  return FRestaurantUIStyle::Warning; // 重新開始
		default: return FRestaurantUIStyle::Danger;  // 離開遊戲
		}
	}

	FText ButtonLabel(int32 Index)
	{
		switch (Index)
		{
		case 0:  return LOCTEXT("Resume", "繼續");
		case 1:  return LOCTEXT("Restart", "重新開始");
		default: return LOCTEXT("Quit", "離開遊戲");
		}
	}
}

const FVector2D UPauseMenuWidget::DesignSize(PauseMenu::Width, PauseMenu::Height);
const FVector2D UPauseMenuWidget::ButtonSize(PauseMenu::ButtonWidth, PauseMenu::ButtonHeight);

FVector2D UPauseMenuWidget::GetButtonCenter(int32 Index)
{
	using namespace PauseMenu;
	const float RowWidth = ButtonCount * ButtonWidth + (ButtonCount - 1) * ButtonGap;
	const float Left = (Width - RowWidth) * 0.5f;
	return FVector2D(Left + Index * (ButtonWidth + ButtonGap) + ButtonWidth * 0.5f, ButtonTop + ButtonHeight * 0.5f);
}

TSharedRef<SWidget> UPauseMenuWidget::RebuildWidget()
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

void UPauseMenuWidget::BuildWidgetTree()
{
	using namespace PauseMenu;

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor(0.02f, 0.02f, 0.03f, 0.9f), 28.f,
		FLinearColor(1.f, 1.f, 1.f, 0.3f), 3.f));
	if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(Background))
	{
		BgSlot->SetPosition(FVector2D::ZeroVector);
		BgSlot->SetSize(DesignSize);
	}

	// 標題、資訊、提示（置中）
	auto AddCenteredText = [this](const FText& Text, int32 FontSize, bool bBold, const FLinearColor& Color, float CenterY) -> UTextBlock*
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(Block, FontSize, bBold);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetJustification(ETextJustify::Center);
		Block->SetText(Text);
		if (UCanvasPanelSlot* TextSlot = RootCanvas->AddChildToCanvas(Block))
		{
			TextSlot->SetAutoSize(true);
			TextSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			TextSlot->SetPosition(FVector2D(Width * 0.5f, CenterY));
		}
		return Block;
	};

	AddCenteredText(LOCTEXT("Title", "暫停中"), TitleFontSize, true, FRestaurantUIStyle::TextPrimary, 62.f);
	InfoText = AddCenteredText(FText::GetEmpty(), InfoFontSize, true, FRestaurantUIStyle::TextPrimary, 140.f);
	AddCenteredText(LOCTEXT("Hint", "看著按鈕或用光線按扳機選擇，再按一次左手選單鍵繼續"), HintFontSize, false, FRestaurantUIStyle::TextDim, 208.f);

	// 按鈕
	ButtonFrames.Reset();
	ButtonHints.Reset();
	ButtonFills.Reset();
	ButtonFillBars.Reset();
	for (int32 Index = 0; Index < ButtonCount; ++Index)
	{
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetPadding(FMargin(0.f));
		Frame->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		if (UCanvasPanelSlot* FrameSlot = RootCanvas->AddChildToCanvas(Frame))
		{
			FrameSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			FrameSlot->SetPosition(GetButtonCenter(Index));
			FrameSlot->SetSize(ButtonSize);
		}

		UOverlay* Content = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		Frame->SetContent(Content);

		UVerticalBox* Labels = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UOverlaySlot* LabelsSlot = Content->AddChildToOverlay(Labels))
		{
			LabelsSlot->SetHorizontalAlignment(HAlign_Center);
			LabelsSlot->SetVerticalAlignment(VAlign_Center);
		}

		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(Label, ButtonFontSize);
		Label->SetJustification(ETextJustify::Center);
		Label->SetText(ButtonLabel(Index));
		if (UVerticalBoxSlot* LabelSlot = Labels->AddChildToVerticalBox(Label))
		{
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
		}

		UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(Hint, ButtonHintFontSize, false);
		Hint->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
		Hint->SetJustification(ETextJustify::Center);
		if (UVerticalBoxSlot* HintSlot = Labels->AddChildToVerticalBox(Hint))
		{
			HintSlot->SetHorizontalAlignment(HAlign_Center);
			HintSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f));
		}

		// 底部進度條：看著時從左填到右
		USizeBox* Fill = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Fill->SetHeightOverride(FillHeight);
		Fill->SetWidthOverride(0.f);
		UBorder* FillBar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		FillBar->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(ButtonColor(Index), FillHeight * 0.5f));
		Fill->SetContent(FillBar);
		if (UOverlaySlot* FillSlot = Content->AddChildToOverlay(Fill))
		{
			FillSlot->SetHorizontalAlignment(HAlign_Left);
			FillSlot->SetVerticalAlignment(VAlign_Bottom);
			FillSlot->SetPadding(FMargin(12.f, 0.f, 12.f, 10.f));
		}

		ButtonFrames.Add(Frame);
		ButtonHints.Add(Hint);
		ButtonFills.Add(Fill);
		ButtonFillBars.Add(FillBar);
	}

	ApplyButtonStyles();
}

void UPauseMenuWidget::SetInfo(int32 Rating, float RemainingSeconds, int32 ServedCount)
{
	if (!InfoText)
	{
		return;
	}
	FText Text;
	if (RemainingSeconds >= 0.f)
	{
		const int32 Total = FMath::CeilToInt(RemainingSeconds);
		const FText Time = FText::FromString(FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60));
		Text = FText::Format(LOCTEXT("InfoWithTime", "評分 {0}　剩餘 {1}　已服務 {2} 位"),
			FText::AsNumber(Rating), Time, FText::AsNumber(ServedCount));
	}
	else
	{
		Text = FText::Format(LOCTEXT("Info", "評分 {0}　已服務 {1} 位"), FText::AsNumber(Rating), FText::AsNumber(ServedCount));
	}
	if (!Text.EqualTo(InfoText->GetText()))
	{
		InfoText->SetText(Text);
		bNeedsRedraw = true;
	}
}

void UPauseMenuWidget::SetButtonHint(int32 Index, const FText& Hint)
{
	if (ButtonHints.IsValidIndex(Index) && !Hint.EqualTo(ButtonHints[Index]->GetText()))
	{
		ButtonHints[Index]->SetText(Hint);
		bNeedsRedraw = true;
	}
}

void UPauseMenuWidget::SetGazeState(int32 InHoveredIndex, float InProgress)
{
	InProgress = InHoveredIndex == INDEX_NONE ? 0.f : FMath::Clamp(InProgress, 0.f, 1.f);
	if (InHoveredIndex != HoveredIndex || !FMath::IsNearlyEqual(InProgress, HoverProgress, 0.002f))
	{
		HoveredIndex = InHoveredIndex;
		HoverProgress = InProgress;
		ApplyButtonStyles();
		bNeedsRedraw = true;
	}
}

void UPauseMenuWidget::PlayOpen()
{
	HoveredIndex = INDEX_NONE;
	HoverProgress = 0.f;
	OpenRemaining = PauseMenu::OpenDuration;
	ApplyButtonStyles();
	bNeedsRedraw = true;
}

bool UPauseMenuWidget::TickMenu(float DeltaSeconds)
{
	bool bAnimating = false;
	if (OpenRemaining > 0.f)
	{
		OpenRemaining = FMath::Max(OpenRemaining - DeltaSeconds, 0.f);
		bAnimating = true;
	}
	if (RootCanvas)
	{
		const float T = 1.f - OpenRemaining / PauseMenu::OpenDuration;
		RootCanvas->SetRenderOpacity(T);
		const float Scale = FMath::Lerp(0.92f, 1.f, 1.f - FMath::Square(1.f - T));
		RootCanvas->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		RootCanvas->SetRenderScale(FVector2D(Scale, Scale));
	}
	const bool bRedraw = bNeedsRedraw || bAnimating;
	bNeedsRedraw = false;
	return bRedraw;
}

void UPauseMenuWidget::ApplyButtonStyles()
{
	using namespace PauseMenu;
	for (int32 Index = 0; Index < ButtonFrames.Num(); ++Index)
	{
		const bool bHovered = Index == HoveredIndex;
		const FLinearColor Color = ButtonColor(Index);
		const FLinearColor Fill = bHovered ? FLinearColor(Color.R * 0.35f, Color.G * 0.35f, Color.B * 0.35f, 0.95f)
		                                   : FRestaurantUIStyle::SlotBackground;
		ButtonFrames[Index]->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(Fill, 18.f, Color, bHovered ? 6.f : 3.f));
		ButtonFrames[Index]->SetRenderScale(FVector2D(bHovered ? 1.06f : 1.f));

		const float FillWidth = (ButtonWidth - 24.f) * (bHovered ? HoverProgress : 0.f);
		ButtonFills[Index]->SetWidthOverride(FillWidth);
		ButtonFillBars[Index]->SetVisibility(FillWidth >= 1.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

#undef LOCTEXT_NAMESPACE
