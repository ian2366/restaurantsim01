#include "UI/RecipeViewWidget.h"

#include "UI/RecipeBoardWidget.h"
#include "UI/RestaurantUIStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "RestaurantRecipeView"

namespace RecipeView
{
	constexpr float BarHeight = 70.f; // 配方圖下面的提示列
	constexpr int32 KeyHintFontSize = 34;
	constexpr float OpenDuration = 0.2f;
}

const FVector2D URecipeViewWidget::DesignSize(URecipeBoardWidget::DesignSize.X, URecipeBoardWidget::DesignSize.Y + RecipeView::BarHeight);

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

	// 提示列的底（整張卡片的深色底，配方圖疊在上半部）
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor(0.02f, 0.02f, 0.03f, 0.97f), 30.f,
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

	// 下面：怎麼關（不寫是哪個鍵：Focus 3／Cosmos 是右手 B、初代 Vive 是右手 Menu、電腦是 R）
	UTextBlock* KeyHint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("KeyHint"));
	FRestaurantUIStyle::StyleText(KeyHint, KeyHintFontSize, false);
	KeyHint->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextPrimary));
	KeyHint->SetText(LOCTEXT("KeyHint", "再按一次看配方鍵收起來"));
	if (UCanvasPanelSlot* HintSlot = RootCanvas->AddChildToCanvas(KeyHint))
	{
		HintSlot->SetAutoSize(true);
		HintSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		HintSlot->SetPosition(FVector2D(DesignSize.X * 0.5f, URecipeBoardWidget::DesignSize.Y + BarHeight * 0.5f));
	}
}

void URecipeViewWidget::PlayOpen()
{
	OpenRemaining = RecipeView::OpenDuration;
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

#undef LOCTEXT_NAMESPACE
