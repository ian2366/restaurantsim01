#include "UI/RatingBarWidget.h"

#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantGameMode.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

#define LOCTEXT_NAMESPACE "RestaurantRatingBar"

// 上方 70 像素留給浮動文字，下方是評分面板
const FVector2D URatingBarWidget::DesignSize(480.f, 180.f);

namespace RatingBar
{
	constexpr float PanelHeight = 110.f;
	constexpr int32 TitleFontSize = 24;
	constexpr int32 ValueFontSize = 34;
	constexpr int32 FloatFontSize = 36;

	FSlateBrush MakeRoundedBrush(const FLinearColor& Color, float Radius)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Color);
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		return Brush;
	}

	void StyleText(UTextBlock* Text, int32 FontSize)
	{
		Text->SetFont(FRestaurantUIStyle::GetFont(FontSize, true));
		Text->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextPrimary));
		Text->SetShadowOffset(FVector2D(2.f, 2.f));
		Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	}
}

TSharedRef<SWidget> URatingBarWidget::RebuildWidget()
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

void URatingBarWidget::BuildWidgetTree()
{
	// Root（Overlay）
	//  ├─ Panel（Border，靠下）
	//  │   └─ VerticalBox
	//  │       ├─ HorizontalBox：「餐廳評分」……「100」
	//  │       └─ SizeBox → ProgressBar
	//  └─ FloatLayer（Canvas，整塊）：浮動文字
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Panel"));
	Panel->SetBrush(RatingBar::MakeRoundedBrush(FRestaurantUIStyle::PanelBackground, 12.f));
	Panel->SetPadding(FMargin(18.f, 10.f, 18.f, 16.f));
	if (UOverlaySlot* PanelSlot = Root->AddChildToOverlay(Panel))
	{
		PanelSlot->SetHorizontalAlignment(HAlign_Fill);
		PanelSlot->SetVerticalAlignment(VAlign_Bottom);
	}

	USizeBox* PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelSize->SetHeightOverride(RatingBar::PanelHeight - 26.f);
	Panel->SetContent(PanelSize);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
	PanelSize->SetContent(Column);

	// 標題列
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("Header"));
	if (UVerticalBoxSlot* HeaderSlot = Column->AddChildToVerticalBox(Header))
	{
		HeaderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		HeaderSlot->SetVerticalAlignment(VAlign_Center);
	}

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
	RatingBar::StyleText(Title, RatingBar::TitleFontSize);
	Title->SetText(LOCTEXT("Title", "餐廳評分"));
	if (UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(Title))
	{
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TitleSlot->SetVerticalAlignment(VAlign_Center);
	}

	ValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ValueText"));
	RatingBar::StyleText(ValueText, RatingBar::ValueFontSize);
	ValueText->SetJustification(ETextJustify::Right);
	if (UHorizontalBoxSlot* ValueSlot = Header->AddChildToHorizontalBox(ValueText))
	{
		ValueSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		ValueSlot->SetVerticalAlignment(VAlign_Center);
	}

	// 進度條
	USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BarSize"));
	BarSize->SetHeightOverride(24.f);
	if (UVerticalBoxSlot* BarSlot = Column->AddChildToVerticalBox(BarSize))
	{
		BarSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
		BarSlot->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}

	Bar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("Bar"));
	FProgressBarStyle BarStyle = Bar->GetWidgetStyle();
	BarStyle.BackgroundImage = RatingBar::MakeRoundedBrush(FRestaurantUIStyle::BarBackground, 8.f);
	BarStyle.FillImage = RatingBar::MakeRoundedBrush(FLinearColor::White, 8.f); // 顏色由 FillColorAndOpacity 決定
	BarStyle.MarqueeImage = BarStyle.FillImage;
	Bar->SetWidgetStyle(BarStyle);
	Bar->SetBarFillType(EProgressBarFillType::LeftToRight);
	BarSize->SetContent(Bar);

	// 浮動文字層
	FloatLayer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("FloatLayer"));
	if (UOverlaySlot* FloatSlot = Root->AddChildToOverlay(FloatLayer))
	{
		FloatSlot->SetHorizontalAlignment(HAlign_Fill);
		FloatSlot->SetVerticalAlignment(VAlign_Fill);
	}

	SetRating(DisplayedRating, 0);
}

void URatingBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	TryBindGameMode();
}

void URatingBarWidget::NativeDestruct()
{
	if (ARestaurantGameMode* GameMode = BoundGameMode.Get())
	{
		GameMode->OnRatingChanged.RemoveDynamic(this, &URatingBarWidget::HandleRatingChanged);
	}
	BoundGameMode.Reset();
	bSyncedAfterBeginPlay = false;

	for (FFloatingText& Floating : FloatingTexts)
	{
		if (UTextBlock* Text = Floating.Text.Get())
		{
			Text->RemoveFromParent();
		}
	}
	FloatingTexts.Reset();

	Super::NativeDestruct();
}

bool URatingBarWidget::TryBindGameMode()
{
	if (BoundGameMode.IsValid())
	{
		return true;
	}

	ARestaurantGameMode* GameMode = ARestaurantGameMode::GetRestaurantGameMode(this);
	if (!GameMode)
	{
		return false;
	}

	BoundGameMode = GameMode;
	MaxRating = GameMode->MaxRating > 0 ? GameMode->MaxRating : 100;
	GameMode->OnRatingChanged.AddUniqueDynamic(this, &URatingBarWidget::HandleRatingChanged);
	SetRating(GameMode->GetRating(), 0);

	UE_LOG(LogRestaurantUI, Log, TEXT("RatingBar: bound to %s, initial rating %d / %d (font: %s)"),
		*GameMode->GetName(), GameMode->GetRating(), MaxRating,
		FRestaurantUIStyle::IsUsingProjectFont() ? TEXT("project font") : TEXT("engine default"));
	return true;
}

void URatingBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!TryBindGameMode())
	{
		return;
	}

	// HUD 可能比 GameMode 的 BeginPlay 早建立：GameMode BeginPlay 之後再同步一次初始分數
	if (!bSyncedAfterBeginPlay)
	{
		ARestaurantGameMode* GameMode = BoundGameMode.Get();
		if (GameMode && GameMode->HasActorBegunPlay())
		{
			bSyncedAfterBeginPlay = true;
			if (GameMode->GetRating() != DisplayedRating)
			{
				SetRating(GameMode->GetRating(), 0);
			}
		}
	}

	UpdateFloatingTexts(InDeltaTime);
}

void URatingBarWidget::HandleRatingChanged(int32 NewRating, int32 Delta)
{
	SetRating(NewRating, Delta);
	UE_LOG(LogRestaurantUI, Log, TEXT("RatingBar: rating changed -> %d (%+d), bar %.0f%%"),
		DisplayedRating, Delta, Bar ? Bar->GetPercent() * 100.f : -1.f);
}

void URatingBarWidget::SetRating(int32 NewRating, int32 Delta)
{
	DisplayedRating = FMath::Clamp(NewRating, 0, MaxRating);
	const FLinearColor Color = GetRatingColor(DisplayedRating);

	if (Bar)
	{
		Bar->SetPercent(MaxRating > 0 ? static_cast<float>(DisplayedRating) / MaxRating : 0.f);
		Bar->SetFillColorAndOpacity(Color);
	}
	if (ValueText)
	{
		ValueText->SetText(FText::AsNumber(DisplayedRating));
		ValueText->SetColorAndOpacity(FSlateColor(Color));
	}
	if (Delta != 0)
	{
		SpawnFloatingText(Delta);
	}
}

FLinearColor URatingBarWidget::GetRatingColor(int32 Rating) const
{
	if (Rating <= 30)
	{
		return FRestaurantUIStyle::Danger;
	}
	if (Rating <= 60)
	{
		return FRestaurantUIStyle::Warning;
	}
	return FRestaurantUIStyle::Good;
}

void URatingBarWidget::SpawnFloatingText(int32 Delta)
{
	if (!WidgetTree || !FloatLayer)
	{
		return;
	}

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	RatingBar::StyleText(Text, RatingBar::FloatFontSize);
	Text->SetText(FText::FromString(FString::Printf(TEXT("%+d"), Delta)));
	Text->SetColorAndOpacity(FSlateColor(Delta > 0 ? FRestaurantUIStyle::Good : FRestaurantUIStyle::Danger));

	UCanvasPanelSlot* TextSlot = FloatLayer->AddChildToCanvas(Text);
	if (!TextSlot)
	{
		return;
	}
	TextSlot->SetAutoSize(true);
	TextSlot->SetAlignment(FVector2D(0.5f, 0.5f));

	// 從分數數字上方出發；同時有好幾個時錯開一點
	FFloatingText Floating;
	Floating.Text = Text;
	Floating.Start = FVector2D(DesignSize.X - 70.f - 45.f * (FloatingTexts.Num() % 3), DesignSize.Y - RatingBar::PanelHeight + 5.f);
	TextSlot->SetPosition(Floating.Start);
	FloatingTexts.Add(Floating);

	UE_LOG(LogRestaurantUI, Log, TEXT("RatingBar: floating text \"%s\" spawned (%s)"),
		*Text->GetText().ToString(), Delta > 0 ? TEXT("green") : TEXT("red"));
}

void URatingBarWidget::UpdateFloatingTexts(float DeltaTime)
{
	for (int32 Index = FloatingTexts.Num() - 1; Index >= 0; --Index)
	{
		FFloatingText& Floating = FloatingTexts[Index];
		UTextBlock* Text = Floating.Text.Get();
		Floating.Age += DeltaTime;
		const float T = Floating.Age / FMath::Max(FloatingTextDuration, 0.1f);

		if (!Text || T >= 1.f)
		{
			if (Text)
			{
				UE_LOG(LogRestaurantUI, Log, TEXT("RatingBar: floating text \"%s\" removed after %.2f s"),
					*Text->GetText().ToString(), Floating.Age);
				Text->RemoveFromParent();
			}
			FloatingTexts.RemoveAt(Index);
			continue;
		}

		if (UCanvasPanelSlot* TextSlot = Cast<UCanvasPanelSlot>(Text->Slot))
		{
			TextSlot->SetPosition(Floating.Start - FVector2D(0.f, FloatingTextRise * T));
		}
		// 前 60% 不透明，後 40% 淡出；剛出現時稍微放大
		Text->SetRenderOpacity(T < 0.6f ? 1.f : 1.f - (T - 0.6f) / 0.4f);
		const float Pop = 1.f + 0.3f * (1.f - FMath::Min(T * 5.f, 1.f));
		Text->SetRenderScale(FVector2D(Pop, Pop));
	}
}

#undef LOCTEXT_NAMESPACE
