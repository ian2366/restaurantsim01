#include "UI/GazeRingWidget.h"

#include "UI/RestaurantUIStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"

namespace GazeRing
{
	constexpr int32 SegmentCount = 36;
	constexpr float Radius = 48.f;          // 圓心到每一小段中心
	constexpr float SegmentWidth = 9.f;
	constexpr float SegmentLength = 14.f;
	constexpr float CenterDotSize = 10.f;
	constexpr float TextCenterY = 86.f;     // 提示文字中心在圓心下方幾像素
	constexpr int32 TextFontSize = 28;    // HTC Vive（每度約 10 像素）看得清楚：1.5 公尺外約 1.35°
	constexpr float PulseScale = 0.18f;

	const FLinearColor DimColor(1.f, 1.f, 1.f, 0.25f);
	const FLinearColor BackingColor(0.f, 0.f, 0.f, 0.45f); // 圈後面的深色底：白牆前也看得清楚
}

const FVector2D UGazeRingWidget::DesignSize(320.f, 320.f);
const float UGazeRingWidget::RingDiameter = (GazeRing::Radius + GazeRing::SegmentLength * 0.5f) * 2.f;

TSharedRef<SWidget> UGazeRingWidget::RebuildWidget()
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

void UGazeRingWidget::BuildWidgetTree()
{
	using namespace GazeRing;

	// RootCanvas
	//  ├─ RingCanvas（整塊，看滿時以圓心放大閃一下）
	//  │   ├─ Segment 0..35（從正上方順時針）
	//  │   └─ CenterDot
	//  └─ TextPill → HintText（圈的下方）
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	const FVector2D Center = DesignSize * 0.5f;

	RingCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RingCanvas"));
	RingCanvas->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	if (UCanvasPanelSlot* RingSlot = RootCanvas->AddChildToCanvas(RingCanvas))
	{
		RingSlot->SetPosition(FVector2D::ZeroVector);
		RingSlot->SetSize(DesignSize);
	}

	// 深色底圈（只有外框的圓）
	{
		const float BackingThickness = SegmentLength + 6.f;
		const float BackingSize = (Radius + BackingThickness * 0.5f) * 2.f;
		RingBacking = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("RingBacking"));
		RingBacking->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor::Transparent, BackingSize * 0.5f, BackingColor, BackingThickness));
		if (UCanvasPanelSlot* BackingSlot = RingCanvas->AddChildToCanvas(RingBacking))
		{
			BackingSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			BackingSlot->SetSize(FVector2D(BackingSize, BackingSize));
			BackingSlot->SetPosition(Center);
		}
	}

	Segments.Reset();
	for (int32 Index = 0; Index < SegmentCount; ++Index)
	{
		const float AngleDeg = 360.f * Index / SegmentCount; // 0 = 正上方，順時針
		const float AngleRad = FMath::DegreesToRadians(AngleDeg);

		UBorder* Segment = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Segment->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor::White, SegmentWidth * 0.5f));
		Segment->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		Segment->SetRenderTransformAngle(AngleDeg); // 長邊朝向圓心
		if (UCanvasPanelSlot* SegmentSlot = RingCanvas->AddChildToCanvas(Segment))
		{
			SegmentSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			SegmentSlot->SetSize(FVector2D(SegmentWidth, SegmentLength));
			SegmentSlot->SetPosition(Center + FVector2D(FMath::Sin(AngleRad), -FMath::Cos(AngleRad)) * Radius);
		}
		Segments.Add(Segment);
	}

	CenterDot = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CenterDot"));
	CenterDot->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor::White, CenterDotSize * 0.5f, FLinearColor(0.f, 0.f, 0.f, 0.7f), 2.f));
	if (UCanvasPanelSlot* DotSlot = RingCanvas->AddChildToCanvas(CenterDot))
	{
		DotSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		DotSlot->SetSize(FVector2D(CenterDotSize, CenterDotSize));
		DotSlot->SetPosition(Center);
	}

	TextPill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("TextPill"));
	TextPill->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::PanelBackground, 16.f));
	TextPill->SetPadding(FMargin(14.f, 2.f, 14.f, 4.f));
	HintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HintText"));
	FRestaurantUIStyle::StyleText(HintText, TextFontSize);
	HintText->SetJustification(ETextJustify::Center);
	TextPill->SetContent(HintText);
	if (UCanvasPanelSlot* TextSlot = RootCanvas->AddChildToCanvas(TextPill))
	{
		TextSlot->SetAutoSize(true);
		TextSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		TextSlot->SetPosition(Center + FVector2D(0.f, TextCenterY));
	}

	ApplyState();
}

void UGazeRingWidget::SetShowCenterDot(bool bShow)
{
	if (bShowCenterDot != bShow)
	{
		bShowCenterDot = bShow;
		ApplyState();
		bNeedsRedraw = true;
	}
}

bool UGazeRingWidget::TickHUD(float DeltaSeconds, bool bInHasTarget, float InProgress, const FText& InText)
{
	InProgress = bInHasTarget ? FMath::Clamp(InProgress, 0.f, 1.f) : 0.f;

	const bool bChanged = bInHasTarget != bHasTarget
		|| !FMath::IsNearlyEqual(InProgress, Progress, 0.001f)
		|| !InText.EqualTo(Text);

	bHasTarget = bInHasTarget;
	Progress = InProgress;
	Text = InText;

	// 剛看滿：閃一下
	const bool bNowCompleted = bHasTarget && Progress >= 0.999f;
	if (bNowCompleted && !bCompleted)
	{
		PulseRemaining = CompletePulseDuration;
		UE_LOG(LogRestaurantUI, Log, TEXT("GazeRing: completed \"%s\""), *Text.ToString());
	}
	bCompleted = bNowCompleted;

	bool bAnimating = false;
	if (PulseRemaining > 0.f)
	{
		PulseRemaining = FMath::Max(PulseRemaining - DeltaSeconds, 0.f);
		bAnimating = true; // 最後一幀（歸零）也要畫，才會回到原本大小
	}

	if (bChanged || bAnimating)
	{
		ApplyState();
	}

	const bool bRedraw = bNeedsRedraw || bChanged || bAnimating;
	bNeedsRedraw = false;
	return bRedraw;
}

void UGazeRingWidget::ApplyState()
{
	using namespace GazeRing;
	if (!RingCanvas)
	{
		return;
	}

	// 圈：看著可以凝視的東西才顯示；進度到哪亮到哪，最後一段漸亮
	const FLinearColor LitColor = bCompleted ? FRestaurantUIStyle::Good : FRestaurantUIStyle::TextPrimary;
	const float Filled = Progress * SegmentCount;
	for (int32 Index = 0; Index < Segments.Num(); ++Index)
	{
		UBorder* Segment = Segments[Index];
		Segment->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

		const float Amount = FMath::Clamp(Filled - Index, 0.f, 1.f); // 1 = 全亮，0 = 暗
		Segment->SetBrushColor(FMath::Lerp(DimColor, LitColor, Amount));
	}

	RingBacking->SetVisibility(bHasTarget ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	CenterDot->SetVisibility(bShowCenterDot ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	CenterDot->SetBrushColor(bCompleted ? FRestaurantUIStyle::Good : FRestaurantUIStyle::TextPrimary);

	const float T = CompletePulseDuration > 0.f ? 1.f - PulseRemaining / CompletePulseDuration : 1.f;
	const float Scale = PulseRemaining > 0.f ? 1.f + PulseScale * FMath::Sin(PI * T) : 1.f;
	RingCanvas->SetRenderScale(FVector2D(Scale, Scale));

	const bool bShowText = bHasTarget && !Text.IsEmpty();
	HintText->SetText(Text);
	HintText->SetColorAndOpacity(FSlateColor(bCompleted ? FRestaurantUIStyle::Good : FRestaurantUIStyle::TextPrimary));
	TextPill->SetVisibility(bShowText ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}
