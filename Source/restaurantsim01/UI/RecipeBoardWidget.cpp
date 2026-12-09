#include "UI/RecipeBoardWidget.h"

#include "UI/RestaurantUIStyle.h"
#include "Core/RestaurantRecipeLibrary.h"
#include "Systems/ItemNameLibrary.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "RestaurantRecipeBoard"

namespace RecipeBoard
{
	constexpr float Width = 1600.f;
	constexpr float Height = 900.f;
	constexpr float BoardPadding = 36.f;
	constexpr float RowHeight = 182.f;
	constexpr float DishIconSize = 120.f;
	constexpr float DishNameWidth = 300.f;
	constexpr float IngredientIconSize = 92.f;
	constexpr float IngredientCellMinWidth = 230.f; // 最小寬度（對齊用），名稱長的（洗過的菜）會自動變寬

	constexpr int32 TitleFontSize = 52;
	constexpr int32 SubtitleFontSize = 30;
	constexpr int32 DishFontSize = 52;
	constexpr int32 SymbolFontSize = 52;
	constexpr int32 IngredientFontSize = 38;
	constexpr int32 PrepFontSize = 30;

	// 原料（冰箱拿的）→ 處理後的食材，反查用
	const ERestaurantItem RawItems[] = { ERestaurantItem::Scallion, ERestaurantItem::Vegetable };
}

const FVector2D URecipeBoardWidget::DesignSize(RecipeBoard::Width, RecipeBoard::Height);

FText URecipeBoardWidget::GetPrepHint(ERestaurantItem Ingredient)
{
	for (ERestaurantItem Raw : RecipeBoard::RawItems)
	{
		const FText RawName = UItemNameLibrary::GetItemDisplayName(Raw);
		if (URestaurantRecipeLibrary::GetChoppedResult(Raw) == Ingredient)
		{
			return FText::Format(LOCTEXT("PrepChop", "{0}→砧板切"), RawName);
		}
		if (URestaurantRecipeLibrary::GetWashedResult(Raw) == Ingredient)
		{
			return FText::Format(LOCTEXT("PrepWash", "{0}→水槽洗"), RawName);
		}
	}
	return FText::GetEmpty();
}

TSharedRef<SWidget> URecipeBoardWidget::RebuildWidget()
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

void URecipeBoardWidget::BuildWidgetTree()
{
	using namespace RecipeBoard;

	// 整張圖：深色圓角底 + 白框（牆是白色的，底色不能太透明）
	UBorder* Background = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Background"));
	Background->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor(0.03f, 0.03f, 0.04f, 0.97f), 30.f,
		FLinearColor(1.f, 1.f, 1.f, 0.35f), 4.f));
	Background->SetPadding(FMargin(BoardPadding, BoardPadding * 0.6f, BoardPadding, BoardPadding * 0.6f));
	WidgetTree->RootWidget = Background;

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Background->SetContent(Column);

	// 標題列：左邊「配方表」，右邊一行做法
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* HeaderSlot = Column->AddChildToVerticalBox(Header))
	{
		HeaderSlot->SetPadding(FMargin(8.f, 0.f, 8.f, 6.f));
	}
	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(Title, TitleFontSize);
	Title->SetText(LOCTEXT("Title", "配方表"));
	Title->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::Highlight));
	if (UHorizontalBoxSlot* TitleSlot = Header->AddChildToHorizontalBox(Title))
	{
		TitleSlot->SetVerticalAlignment(VAlign_Center);
		TitleSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	UTextBlock* Subtitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(Subtitle, SubtitleFontSize, false);
	Subtitle->SetText(LOCTEXT("Subtitle", "食材放進組裝區 → 空手拿走 → 對客人上菜"));
	Subtitle->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
	if (UHorizontalBoxSlot* SubtitleSlot = Header->AddChildToHorizontalBox(Subtitle))
	{
		SubtitleSlot->SetVerticalAlignment(VAlign_Center);
	}

	for (const FRestaurantRecipe& Recipe : URestaurantRecipeLibrary::GetAllRecipes())
	{
		AddRecipeRow(Column, Recipe);
	}
}

void URecipeBoardWidget::AddRecipeRow(UVerticalBox* Parent, const FRestaurantRecipe& Recipe)
{
	using namespace RecipeBoard;

	// 每道菜一列，列和列之間用淡色底區分
	UBorder* RowBg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	RowBg->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FLinearColor(1.f, 1.f, 1.f, 0.05f), 18.f));
	RowBg->SetPadding(FMargin(14.f, 4.f));
	if (UVerticalBoxSlot* RowSlot = Parent->AddChildToVerticalBox(RowBg))
	{
		RowSlot->SetPadding(FMargin(0.f, 5.f));
	}

	USizeBox* RowSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	RowSize->SetHeightOverride(RowHeight - 18.f);
	RowBg->SetContent(RowSize);

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	RowSize->SetContent(Row);

	// 菜：圖示 + 菜名（固定寬度，食材才會對齊）
	USizeBox* DishIconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	DishIconBox->SetWidthOverride(DishIconSize);
	DishIconBox->SetHeightOverride(DishIconSize);
	if (UTexture2D* Icon = FRestaurantUIStyle::FindItemIcon(Recipe.Dish))
	{
		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Image->SetBrushFromTexture(Icon, false);
		DishIconBox->SetContent(Image);
	}
	if (UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(DishIconBox))
	{
		IconSlot->SetVerticalAlignment(VAlign_Center);
		IconSlot->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
	}

	USizeBox* DishNameBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	DishNameBox->SetWidthOverride(DishNameWidth);
	UTextBlock* DishName = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(DishName, DishFontSize);
	DishName->SetText(UItemNameLibrary::GetItemDisplayName(Recipe.Dish));
	DishName->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::ItemDish));
	DishNameBox->SetContent(DishName);
	if (UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(DishNameBox))
	{
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	if (UHorizontalBoxSlot* EqSlot = Row->AddChildToHorizontalBox(MakeSymbol(LOCTEXT("Equals", "＝"))))
	{
		EqSlot->SetVerticalAlignment(VAlign_Center);
		EqSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
	}

	for (int32 Index = 0; Index < Recipe.Ingredients.Num(); ++Index)
	{
		if (Index > 0)
		{
			if (UHorizontalBoxSlot* PlusSlot = Row->AddChildToHorizontalBox(MakeSymbol(LOCTEXT("Plus", "＋"))))
			{
				PlusSlot->SetVerticalAlignment(VAlign_Center);
			}
		}
		if (UHorizontalBoxSlot* CellSlot = Row->AddChildToHorizontalBox(MakeItemCell(Recipe.Ingredients[Index], IngredientIconSize, IngredientFontSize, true)))
		{
			CellSlot->SetVerticalAlignment(VAlign_Center);
			CellSlot->SetPadding(FMargin(6.f, 0.f));
		}
	}
}

UWidget* URecipeBoardWidget::MakeItemCell(ERestaurantItem Item, float IconSize, int32 NameFontSize, bool bShowPrep)
{
	using namespace RecipeBoard;

	USizeBox* Cell = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Cell->SetMinDesiredWidth(IngredientCellMinWidth);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Cell->SetContent(Box);

	// 圖示 + 名稱同一行，名稱用物品類別的顏色（跟物品欄一樣）
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* LineSlot = Box->AddChildToVerticalBox(Line))
	{
		LineSlot->SetHorizontalAlignment(HAlign_Center);
	}
	if (UTexture2D* Icon = FRestaurantUIStyle::FindItemIcon(Item))
	{
		USizeBox* IconBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		IconBox->SetWidthOverride(IconSize);
		IconBox->SetHeightOverride(IconSize);
		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Image->SetBrushFromTexture(Icon, false);
		IconBox->SetContent(Image);
		if (UHorizontalBoxSlot* IconSlot = Line->AddChildToHorizontalBox(IconBox))
		{
			IconSlot->SetVerticalAlignment(VAlign_Center);
			IconSlot->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
		}
	}
	UTextBlock* Name = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(Name, NameFontSize);
	Name->SetText(UItemNameLibrary::GetItemDisplayName(Item));
	if (UHorizontalBoxSlot* NameSlot = Line->AddChildToHorizontalBox(Name))
	{
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	// 要先處理的食材：下面一行黃字「蔥→砧板切」
	const FText Prep = bShowPrep ? GetPrepHint(Item) : FText::GetEmpty();
	if (!Prep.IsEmpty())
	{
		UTextBlock* PrepText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FRestaurantUIStyle::StyleText(PrepText, PrepFontSize);
		PrepText->SetText(Prep);
		PrepText->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::Warning));
		if (UVerticalBoxSlot* PrepSlot = Box->AddChildToVerticalBox(PrepText))
		{
			PrepSlot->SetHorizontalAlignment(HAlign_Center);
			PrepSlot->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		}
	}
	return Cell;
}

UWidget* URecipeBoardWidget::MakeSymbol(const FText& Symbol)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FRestaurantUIStyle::StyleText(Text, RecipeBoard::SymbolFontSize);
	Text->SetText(Symbol);
	Text->SetColorAndOpacity(FSlateColor(FRestaurantUIStyle::TextDim));
	return Text;
}

#undef LOCTEXT_NAMESPACE
