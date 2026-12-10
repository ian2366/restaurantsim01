#include "UI/ResultsWidget.h"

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

#define LOCTEXT_NAMESPACE "RestaurantResults"

namespace Results
{
	constexpr float Width = 820.f;
	constexpr float Height = 760.f;
	constexpr float StarsY = 142.f;      // 星星的中心
	constexpr float StarSpacing = 96.f;
	constexpr float StarHintY = 212.f;
	const FLinearColor LegendColor(0.72f, 0.45f, 1.f); // 都市傳說結局的標題（紫）
	constexpr float RatingY = 264.f;
	constexpr float RowsTop = 324.f;     // 第一行統計的中心
	constexpr float RowHeight = 50.f;
	constexpr float RowsHalfWidth = 270.f;
	constexpr float ButtonWidth = 300.f;
	constexpr float ButtonHeight = 130.f;
	constexpr float ButtonGap = 40.f;
	constexpr float ButtonTop = 594.f;
	constexpr float FillHeight = 10.f;

	constexpr int32 TitleFontSize = 46;
	constexpr int32 RatingFontSize = 36;
	constexpr int32 StarFontSize = 72;
	constexpr int32 StarHintFontSize = 24;
	const FLinearColor StarOff(0.32f, 0.32f, 0.36f, 1.f); // 沒拿到的星星
	constexpr int32 RowFontSize = 30;
	constexpr int32 ButtonFontSize = 36;
	constexpr int32 ButtonHintFontSize = 20;

	FLinearColor ButtonColor(int32 Index)
	{
		return Index == 0 ? FRestaurantUIStyle::Good : FRestaurantUIStyle::Danger;
	}

	FLinearColor RatingColor(int32 Rating)
	{
		// 跟評分條一樣：30（含）以下紅、31～60 黃、61 以上綠
		return Rating <= 30 ? FRestaurantUIStyle::Danger : (Rating <= 60 ? FRestaurantUIStyle::Warning : FRestaurantUIStyle::Good);
	}

	FText FormatTime(float Seconds)
	{
		const int32 Total = FMath::Max(FMath::FloorToInt(Seconds), 0);
		return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60));
	}
}

const FVector2D UResultsWidget::DesignSize(Results::Width, Results::Height);
const FVector2D UResultsWidget::ButtonSize(Results::ButtonWidth, Results::ButtonHeight);

FVector2D UResultsWidget::GetButtonCenter(int32 Index)
{
	using namespace Results;
	const float RowWidth = ButtonCount * ButtonWidth + (ButtonCount - 1) * ButtonGap;
	const float Left = (Width - RowWidth) * 0.5f;
	return FVector2D(Left + Index * (ButtonWidth + ButtonGap) + ButtonWidth * 0.5f, ButtonTop + ButtonHeight * 0.5f);
}

TSharedRef<SWidget> UResultsWidget::RebuildWidget()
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

void UResultsWidget::BuildWidgetTree()
{
	using namespace Results;

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor(0.02f, 0.02f, 0.03f, 0.96f), 28.f,
		FLinearColor(1.f, 1.f, 1.f, 0.3f), 3.f));
	if (UCanvasPanelSlot* BgSlot = RootCanvas->AddChildToCanvas(Background))
	{
		BgSlot->SetPosition(FVector2D::ZeroVector);
		BgSlot->SetSize(DesignSize);
	}

	auto AddText = [this](int32 FontSize, bool bBold, const FVector2D& Position, const FVector2D& Alignment, ETextJustify::Type Justify) -> UTextBlock*
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(Block, FontSize, bBold);
		Block->SetJustification(Justify);
		if (UCanvasPanelSlot* TextSlot = RootCanvas->AddChildToCanvas(Block))
		{
			TextSlot->SetAutoSize(true);
			TextSlot->SetAlignment(Alignment);
			TextSlot->SetPosition(Position);
		}
		return Block;
	};

	TitleText = AddText(TitleFontSize, true, FVector2D(Width * 0.5f, 62.f), FVector2D(0.5f, 0.5f), ETextJustify::Center);
	RatingText = AddText(RatingFontSize, true, FVector2D(Width * 0.5f, RatingY), FVector2D(0.5f, 0.5f), ETextJustify::Center);

	// 星星：3 個「★」，拿到的金色、沒拿到的灰色
	StarTexts.Reset();
	for (int32 Index = 0; Index < MaxStars; ++Index)
	{
		UTextBlock* Star = AddText(StarFontSize, true, FVector2D(Width * 0.5f + (Index - 1) * StarSpacing, StarsY), FVector2D(0.5f, 0.5f), ETextJustify::Center);
		Star->SetText(LOCTEXT("Star", "★"));
		Star->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		StarTexts.Add(Star);
	}
	StarHintText = AddText(StarHintFontSize, false, FVector2D(Width * 0.5f, StarHintY), FVector2D(0.5f, 0.5f), ETextJustify::Center);
	StarHintText->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));

	// 統計：左邊名稱、右邊數字
	const FText Labels[] = {
		LOCTEXT("Served", "服務完成"),
		LOCTEXT("RanOut", "等太久離開"),
		LOCTEXT("Wrong", "給錯餐點"),
		LOCTEXT("Killed", "打倒客人"),
		LOCTEXT("Time", "營業時間"),
	};
	const FText Units[] = {
		LOCTEXT("UnitPeople", " 位"), LOCTEXT("UnitPeople2", " 位"), LOCTEXT("UnitTimes", " 次"), LOCTEXT("UnitPeople3", " 位"), FText::GetEmpty(),
	};
	Rows.Reset();
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Labels); ++Index)
	{
		const float Y = RowsTop + Index * RowHeight;
		FRow Row;
		Row.Label = AddText(RowFontSize, false, FVector2D(Width * 0.5f - RowsHalfWidth, Y), FVector2D(0.f, 0.5f), ETextJustify::Left);
		Row.Label->SetText(Labels[Index]);
		Row.Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.88f, 1.f)));
		Row.Value = AddText(RowFontSize, true, FVector2D(Width * 0.5f + RowsHalfWidth, Y), FVector2D(1.f, 0.5f), ETextJustify::Right);
		Row.Unit = Units[Index];
		Row.bTime = Index == UE_ARRAY_COUNT(Labels) - 1;
		Rows.Add(Row);
	}

	// 按鈕
	const FText ButtonLabels[ButtonCount] = { LOCTEXT("Again", "再玩一次"), LOCTEXT("Quit", "離開遊戲") };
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

		UVerticalBox* LabelBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UOverlaySlot* LabelsSlot = Content->AddChildToOverlay(LabelBox))
		{
			LabelsSlot->SetHorizontalAlignment(HAlign_Center);
			LabelsSlot->SetVerticalAlignment(VAlign_Center);
		}
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(Label, ButtonFontSize);
		Label->SetText(ButtonLabels[Index]);
		if (UVerticalBoxSlot* LabelSlot = LabelBox->AddChildToVerticalBox(Label))
		{
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
		}
		UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(Hint, ButtonHintFontSize, false);
		Hint->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
		if (UVerticalBoxSlot* HintSlot = LabelBox->AddChildToVerticalBox(Hint))
		{
			HintSlot->SetHorizontalAlignment(HAlign_Center);
			HintSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f));
		}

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
	ApplyCountUp();
}

void UResultsWidget::ShowResults(const FRestaurantResultsData& Data)
{
	if (!TitleText)
	{
		return;
	}
	FText Title;
	FLinearColor TitleColor = FRestaurantUIStyle::Good;
	FText EndingLine; // 打人結局的說明，放在星星下面那行
	switch (Data.Ending)
	{
	case ERestaurantEnding::Failed:
		Title = LOCTEXT("Failed", "餐廳倒閉了……");
		TitleColor = FRestaurantUIStyle::Danger;
		break;
	case ERestaurantEnding::Villain:
		Title = LOCTEXT("Villain", "黑心名廚");
		TitleColor = FRestaurantUIStyle::Warning;
		EndingLine = LOCTEXT("VillainLine", "菜很好吃，但客人越來越少…");
		break;
	case ERestaurantEnding::Police:
		Title = LOCTEXT("Police", "警察查封");
		TitleColor = FRestaurantUIStyle::Danger;
		EndingLine = LOCTEXT("PoliceLine", "警察來了，餐廳被查封");
		break;
	case ERestaurantEnding::Legend:
		Title = LOCTEXT("Legend", "都市傳說");
		TitleColor = Results::LegendColor;
		EndingLine = LOCTEXT("LegendLine", "這家店成了都市傳說，再也沒人敢靠近");
		break;
	default:
		Title = LOCTEXT("Cleared", "打烊囉！今天辛苦了");
		break;
	}
	TitleText->SetText(Title);
	TitleText->SetColorAndOpacity(FSlateColor(TitleColor));

	RatingText->SetText(FText::Format(LOCTEXT("Rating", "最終評分 {0}"), FText::AsNumber(Data.Rating)));
	RatingText->SetColorAndOpacity(FSlateColor(Results::RatingColor(Data.Rating)));

	EarnedStars = FMath::Clamp(Data.bCleared ? Data.Stars : 0, 0, MaxStars);
	FText StarHint;
	if (!Data.bCleared)
	{
		StarHint = LOCTEXT("StarHintFailed", "餐廳倒閉，沒有星星");
	}
	else if (EarnedStars >= MaxStars)
	{
		StarHint = LOCTEXT("StarHintPerfect", "滿分營業！");
	}
	else if (Data.ServedToNextStar > 0)
	{
		StarHint = FText::Format(LOCTEXT("StarHintNext", "再服務 {0} 位就能拿到 {1} 星"),
			FText::AsNumber(Data.ServedToNextStar), FText::AsNumber(EarnedStars + 1));
	}
	const bool bEndingLine = !EndingLine.IsEmpty();
	StarHintText->SetText(bEndingLine ? EndingLine : StarHint);
	StarHintText->SetColorAndOpacity(FSlateColor(bEndingLine ? TitleColor : FRestaurantUIStyle::TextDim));

	const float Targets[] = {
		static_cast<float>(Data.ServedCount), static_cast<float>(Data.RanOutCount),
		static_cast<float>(Data.WrongItemCount), static_cast<float>(Data.KilledCount), Data.ElapsedSeconds,
	};
	for (int32 Index = 0; Index < Rows.Num() && Index < UE_ARRAY_COUNT(Targets); ++Index)
	{
		Rows[Index].Target = FMath::Max(Targets[Index], 0.f);
	}

	HoveredIndex = INDEX_NONE;
	HoverProgress = 0.f;
	AnimTime = 0.f;
	bAnimating = true;
	ApplyButtonStyles();
	ApplyCountUp();
	bNeedsRedraw = true;
}

void UResultsWidget::SetButtonHint(int32 Index, const FText& Hint)
{
	if (ButtonHints.IsValidIndex(Index) && !Hint.EqualTo(ButtonHints[Index]->GetText()))
	{
		ButtonHints[Index]->SetText(Hint);
		bNeedsRedraw = true;
	}
}

void UResultsWidget::SetGazeState(int32 InHoveredIndex, float InProgress)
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

bool UResultsWidget::TickResults(float DeltaSeconds)
{
	const bool bWasAnimating = bAnimating;
	if (bAnimating)
	{
		AnimTime += DeltaSeconds;
		if (AnimTime >= GetTotalAnimTime())
		{
			bAnimating = false;
		}
		ApplyCountUp();
	}
	const bool bRedraw = bNeedsRedraw || bWasAnimating;
	bNeedsRedraw = false;
	return bRedraw;
}

float UResultsWidget::GetStarsStartTime() const
{
	return CountUpDuration + RowStagger * FMath::Max(Rows.Num() - 1, 0);
}

float UResultsWidget::GetTotalAnimTime() const
{
	constexpr float StarPopDuration = 0.35f;
	return GetStarsStartTime() + StarStagger * FMath::Max(EarnedStars - 1, 0) + (EarnedStars > 0 ? StarPopDuration : 0.f);
}

void UResultsWidget::ApplyCountUp()
{
	// 星星：數字跳完後，拿到的星星一顆一顆蹦出來（放大再縮回）；沒拿到的直接顯示灰色
	const float StarsStart = GetStarsStartTime();
	for (int32 Index = 0; Index < StarTexts.Num(); ++Index)
	{
		UTextBlock* Star = StarTexts[Index];
		const bool bEarned = Index < EarnedStars;
		Star->SetColorAndOpacity(FSlateColor(bEarned ? FRestaurantUIStyle::Highlight : Results::StarOff));
		float Opacity = 1.f;
		float Scale = 1.f;
		if (bAnimating)
		{
			if (bEarned)
			{
				const float Local = (AnimTime - StarsStart - Index * StarStagger) / 0.35f;
				const float T = FMath::Clamp(Local, 0.f, 1.f);
				Opacity = Local <= 0.f ? 0.f : 1.f;
				Scale = 1.f + 0.6f * FMath::Sin(T * UE_PI) * (1.f - T * 0.5f); // 蹦一下
			}
			else
			{
				Opacity = AnimTime >= StarsStart ? 1.f : 0.f;
			}
		}
		Star->SetRenderOpacity(Opacity);
		Star->SetRenderScale(FVector2D(Scale));
	}
	if (StarHintText)
	{
		StarHintText->SetRenderOpacity(!bAnimating || AnimTime >= StarsStart ? 1.f : 0.f);
	}

	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		FRow& Row = Rows[Index];
		const float Local = (AnimTime - Index * RowStagger) / FMath::Max(CountUpDuration, 0.01f);
		const float T = bAnimating ? FMath::Clamp(Local, 0.f, 1.f) : 1.f;
		const float Eased = 1.f - FMath::Square(1.f - T);
		const float Shown = Row.Target * Eased;

		Row.Value->SetText(Row.bTime
			? Results::FormatTime(Shown)
			: FText::Format(LOCTEXT("Count", "{0}{1}"), FText::AsNumber(FMath::RoundToInt(Shown)), Row.Unit));
		const float Opacity = bAnimating ? FMath::Clamp(Local * 3.f, 0.f, 1.f) : 1.f; // 一行一行出現
		Row.Label->SetRenderOpacity(Opacity);
		Row.Value->SetRenderOpacity(Opacity);
	}
}

void UResultsWidget::ApplyButtonStyles()
{
	using namespace Results;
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
