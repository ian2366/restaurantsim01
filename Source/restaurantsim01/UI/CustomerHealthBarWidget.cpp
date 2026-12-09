#include "UI/CustomerHealthBarWidget.h"

#include "UI/RestaurantUIStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"

namespace HealthBar
{
	constexpr float Width = 200.f;
	constexpr float Height = 22.f;
	constexpr float Inset = 4.f;                       // 填色條和外框之間
	constexpr float InnerWidth = Width - Inset * 2.f;
	constexpr float InnerHeight = Height - Inset * 2.f;
	constexpr float HitDuration = 0.2f;
	constexpr float HitScale = 0.15f;

	const FLinearColor TrailColor(1.f, 1.f, 1.f, 0.85f);
}

const FVector2D UCustomerHealthBarWidget::DesignSize(HealthBar::Width + 40.f, HealthBar::Height + 20.f);

TSharedRef<SWidget> UCustomerHealthBarWidget::RebuildWidget()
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

void UCustomerHealthBarWidget::BuildWidgetTree()
{
	using namespace HealthBar;

	// RootCanvas
	//  └─ Frame（深色外框，放在正中央，扣血時彈一下）
	//      └─ Inner Canvas
	//          ├─ Trail（白色殘影）
	//          └─ Fill（目前血量）
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
	Frame->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::PanelBackground, Height * 0.5f,
		FLinearColor(0.f, 0.f, 0.f, 0.9f), 2.f));
	Frame->SetPadding(FMargin(Inset));
	Frame->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	if (UCanvasPanelSlot* FrameSlot = RootCanvas->AddChildToCanvas(Frame))
	{
		FrameSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		FrameSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		FrameSlot->SetSize(FVector2D(Width, Height));
		FrameSlot->SetPosition(FVector2D::ZeroVector);
	}

	UCanvasPanel* Inner = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Inner"));
	Frame->SetContent(Inner);

	Trail = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Trail"));
	Trail->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(TrailColor, InnerHeight * 0.5f));
	Inner->AddChildToCanvas(Trail);

	Fill = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Fill"));
	Fill->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::Good, InnerHeight * 0.5f));
	Inner->AddChildToCanvas(Fill);

	ApplyState();
}

void UCustomerHealthBarWidget::SetHealth(float Ratio, bool bAnimate)
{
	Ratio = FMath::Clamp(Ratio, 0.f, 1.f);
	if (bAnimate && Ratio < HealthRatio)
	{
		TrailRatio = FMath::Max(TrailRatio, HealthRatio); // 殘影從舊的血量開始縮
		TrailHold = TrailDelay;
		HitRemaining = HealthBar::HitDuration;
	}
	else
	{
		TrailRatio = Ratio;
	}
	HealthRatio = Ratio;
	ApplyState();
	bNeedsRedraw = true;
}

bool UCustomerHealthBarWidget::TickBar(float DeltaSeconds)
{
	bool bAnimating = false;

	if (HitRemaining > 0.f)
	{
		HitRemaining = FMath::Max(HitRemaining - DeltaSeconds, 0.f);
		bAnimating = true;
	}

	if (TrailRatio > HealthRatio)
	{
		if (TrailHold > 0.f)
		{
			TrailHold -= DeltaSeconds;
		}
		else
		{
			TrailRatio = FMath::Max(TrailRatio - TrailSpeed * DeltaSeconds, HealthRatio);
		}
		bAnimating = true;
	}

	if (bAnimating)
	{
		ApplyState();
	}

	const bool bRedraw = bNeedsRedraw || bAnimating;
	bNeedsRedraw = false;
	return bRedraw;
}

void UCustomerHealthBarWidget::ApplyState()
{
	using namespace HealthBar;
	if (!Fill)
	{
		return;
	}

	auto SetBarWidth = [](UBorder* Bar, float Ratio)
	{
		if (UCanvasPanelSlot* BarSlot = Cast<UCanvasPanelSlot>(Bar->Slot))
		{
			BarSlot->SetPosition(FVector2D::ZeroVector);
			// 圓角條太短會變形：比高度短時就藏起來
			const float W = InnerWidth * Ratio;
			BarSlot->SetSize(FVector2D(FMath::Max(W, InnerHeight), InnerHeight));
			Bar->SetVisibility(W >= 1.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		}
	};
	SetBarWidth(Fill, HealthRatio);
	SetBarWidth(Trail, TrailRatio);

	// 顏色：滿血綠 → 一半黃 → 快沒血紅
	const FLinearColor Color = HealthRatio > 0.5f
		? FMath::Lerp(FRestaurantUIStyle::Warning, FRestaurantUIStyle::Good, (HealthRatio - 0.5f) * 2.f)
		: FMath::Lerp(FRestaurantUIStyle::Danger, FRestaurantUIStyle::Warning, HealthRatio * 2.f);
	Fill->SetBrushColor(Color);

	const float T = 1.f - HitRemaining / HitDuration;
	const float Scale = HitRemaining > 0.f ? 1.f + HitScale * FMath::Sin(PI * T) : 1.f;
	Frame->SetRenderScale(FVector2D(Scale, Scale));
}
