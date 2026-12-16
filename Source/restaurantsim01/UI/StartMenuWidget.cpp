#include "UI/StartMenuWidget.h"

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

#define LOCTEXT_NAMESPACE "RestaurantStartMenu"

namespace StartMenu
{
	constexpr float Width = 860.f;
	constexpr float Height = 866.f;
	constexpr float HowToTop = 202.f;   // 第一行操作說明的中心
	constexpr float HowToStep = 42.f;   // 10 行（12/16 按鍵表，#60、#31），字 26 不縮小
	constexpr float KeyColumnX = 60.f;  // 按鍵那一欄的左邊（整塊說明置中）
	constexpr float DescColumnX = 300.f;
	constexpr float ButtonWidth = 300.f;
	constexpr float ButtonHeight = 140.f;
	constexpr float ButtonGap = 40.f;
	constexpr float ButtonTop = 684.f;
	constexpr float HintY = ButtonTop - 48.f;
	constexpr float FillHeight = 10.f;
	constexpr float OpenDuration = 0.25f;

	constexpr int32 TitleFontSize = 56;
	constexpr int32 SubtitleFontSize = 26;
	constexpr int32 HowToFontSize = 26;
	constexpr int32 HintFontSize = 24;
	constexpr int32 ButtonFontSize = 36;
	constexpr int32 ButtonHintFontSize = 20;

	FLinearColor ButtonColor(int32 Index)
	{
		return Index == 0 ? FRestaurantUIStyle::Good : FRestaurantUIStyle::Danger;
	}
}

const FVector2D UStartMenuWidget::DesignSize(StartMenu::Width, StartMenu::Height);
const FVector2D UStartMenuWidget::ButtonSize(StartMenu::ButtonWidth, StartMenu::ButtonHeight);

FVector2D UStartMenuWidget::GetButtonCenter(int32 Index)
{
	using namespace StartMenu;
	const float RowWidth = ButtonCount * ButtonWidth + (ButtonCount - 1) * ButtonGap;
	const float Left = (Width - RowWidth) * 0.5f;
	return FVector2D(Left + Index * (ButtonWidth + ButtonGap) + ButtonWidth * 0.5f, ButtonTop + ButtonHeight * 0.5f);
}

TSharedRef<SWidget> UStartMenuWidget::RebuildWidget()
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

void UStartMenuWidget::BuildWidgetTree()
{
	using namespace StartMenu;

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

	UTextBlock* Title = AddText(TitleFontSize, true, FVector2D(Width * 0.5f, 66.f), FVector2D(0.5f, 0.5f), ETextJustify::Center);
	Title->SetText(LOCTEXT("Title", "瘋狂廚房"));
	Title->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::Highlight));

	SubtitleText = AddText(SubtitleFontSize, false, FVector2D(Width * 0.5f, 130.f), FVector2D(0.5f, 0.5f), ETextJustify::Center);
	SubtitleText->SetColorAndOpacity(FSlateColor(FLinearColor(0.85f, 0.85f, 0.88f, 1.f)));
	SetLevelDuration(600.f);

	// 操作說明：按鍵（黃）＋做什麼（白），照 alex 12/16 的按鍵表（Release focus3-2026-12-14，#60 走路／換格、#31 用手抓）：Focus 3／Cosmos（蘑菇頭＋ABXY）為主，初代 Vive 不一樣的寫在括號裡
	const FText Keys[] = {
		LOCTEXT("KeyGaze", "看著客人 1 秒"),
		LOCTEXT("KeyTrigger", "光線＋扳機"),
		LOCTEXT("KeyGrab", "右握把"),
		LOCTEXT("KeySwing", "揮動手把"),
		LOCTEXT("KeyMove", "左蘑菇頭"),
		LOCTEXT("KeySlot", "右蘑菇頭左右"),
		LOCTEXT("KeyTeleport", "右蘑菇頭前推"),
		LOCTEXT("KeyTurn", "左手 X／Y"),
		LOCTEXT("KeyMenu", "左手選單鍵"),
		LOCTEXT("KeyRecipe", "右手 B 鍵"),
	};
	const FText Descs[] = {
		LOCTEXT("DescGaze", "查看點單和耐心"),
		LOCTEXT("DescTrigger", "拿取、放入、出餐"),
		LOCTEXT("DescGrab", "用手抓放東西、碰按鈕"),
		LOCTEXT("DescSwing", "打客人（不扣分）"),
		LOCTEXT("DescMove", "走路（初代 Vive 左觸控板上下）"),
		LOCTEXT("DescSlot", "換物品欄（初代 Vive 左右握把）"),
		LOCTEXT("DescTeleport", "放開瞬移（初代 Vive 右觸控板）"),
		LOCTEXT("DescTurn", "轉向（初代 Vive 左觸控板左右）"),
		LOCTEXT("DescMenu", "暫停遊戲"),
		LOCTEXT("DescRecipe", "看配方（初代 Vive 右選單鍵）"),
	};
	static_assert(UE_ARRAY_COUNT(Keys) == UE_ARRAY_COUNT(Descs), "Keys and Descs must match");
	static_assert(HowToTop + (UE_ARRAY_COUNT(Keys) - 1) * HowToStep + HowToStep < HintY, "How-to rows must end above the hint");
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
	{
		const float Y = HowToTop + Index * HowToStep;
		UTextBlock* Key = AddText(HowToFontSize, true, FVector2D(KeyColumnX, Y), FVector2D(0.f, 0.5f), ETextJustify::Left);
		Key->SetText(Keys[Index]);
		Key->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::Highlight));
		UTextBlock* Desc = AddText(HowToFontSize, false, FVector2D(DescColumnX, Y), FVector2D(0.f, 0.5f), ETextJustify::Left);
		Desc->SetText(Descs[Index]);
	}

	UTextBlock* Hint = AddText(HintFontSize, false, FVector2D(Width * 0.5f, HintY), FVector2D(0.5f, 0.5f), ETextJustify::Center);
	Hint->SetText(LOCTEXT("Hint", "看著按鈕，或用光線指著按扳機"));
	Hint->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));

	// 按鈕（跟暫停選單、結算畫面一樣的樣式）
	const FText ButtonLabels[ButtonCount] = { LOCTEXT("Start", "開始營業"), LOCTEXT("Quit", "離開遊戲") };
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
		UTextBlock* ButtonHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(ButtonHint, ButtonHintFontSize, false);
		ButtonHint->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
		if (UVerticalBoxSlot* HintSlot = LabelBox->AddChildToVerticalBox(ButtonHint))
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
		ButtonHints.Add(ButtonHint);
		ButtonFills.Add(Fill);
		ButtonFillBars.Add(FillBar);
	}

	ApplyButtonStyles();
}

void UStartMenuWidget::SetLevelDuration(float Seconds)
{
	if (!SubtitleText)
	{
		return;
	}
	const int32 Minutes = FMath::Max(FMath::RoundToInt(Seconds / 60.f), 1);
	SubtitleText->SetText(FText::Format(LOCTEXT("Subtitle", "營業 {0} 分鐘・評分扣到 0 就倒閉"), FText::AsNumber(Minutes)));
	bNeedsRedraw = true;
}

void UStartMenuWidget::SetButtonHint(int32 Index, const FText& Hint)
{
	if (ButtonHints.IsValidIndex(Index) && !Hint.EqualTo(ButtonHints[Index]->GetText()))
	{
		ButtonHints[Index]->SetText(Hint);
		bNeedsRedraw = true;
	}
}

void UStartMenuWidget::SetGazeState(int32 InHoveredIndex, float InProgress)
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

void UStartMenuWidget::PlayOpen()
{
	HoveredIndex = INDEX_NONE;
	HoverProgress = 0.f;
	ApplyButtonStyles();
	OpenRemaining = StartMenu::OpenDuration;
	bNeedsRedraw = true;
}

bool UStartMenuWidget::TickMenu(float DeltaSeconds)
{
	bool bAnimating = false;
	if (OpenRemaining > 0.f && RootCanvas)
	{
		OpenRemaining = FMath::Max(OpenRemaining - DeltaSeconds, 0.f);
		bAnimating = true;
		const float T = 1.f - OpenRemaining / StartMenu::OpenDuration;
		RootCanvas->SetRenderOpacity(T);
		const float Scale = FMath::Lerp(0.92f, 1.f, 1.f - FMath::Square(1.f - T));
		RootCanvas->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		RootCanvas->SetRenderScale(FVector2D(Scale, Scale));
	}
	const bool bRedraw = bNeedsRedraw || bAnimating;
	bNeedsRedraw = false;
	return bRedraw;
}

void UStartMenuWidget::ApplyButtonStyles()
{
	using namespace StartMenu;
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
