#include "Interaction/FoodThrowPrompt.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/SphereComponent.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Interaction/FoodThrowConfig.h"
#include "Systems/Customer.h"
#include "UI/RestaurantUIStyle.h"

namespace
{
	constexpr float WorldScale = 0.08f;   // 420 px 寬 → 約 34 cm
	constexpr float SideOffset = 35.f;    // 頭的右邊幾公分（從玩家看過去）
	constexpr float UpOffset = 10.f;
}

const FVector2D UFoodThrowPromptWidget::DesignSize(420.f, 96.f);

void UFoodThrowPromptWidget::SetText(const FText& InText)
{
	PendingText = InText;
	if (Label)
	{
		Label->SetText(InText);
	}
}

TSharedRef<SWidget> UFoodThrowPromptWidget::RebuildWidget()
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

void UFoodThrowPromptWidget::BuildWidgetTree()
{
	// 深色圓角底 + 白字（跟遊戲其他提示一樣的樣子）
	UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Frame"));
	Frame->SetBrush(FRestaurantUIStyle::MakeRoundedBrush(FRestaurantUIStyle::PanelBackground, DesignSize.Y * 0.5f,
		FRestaurantUIStyle::Highlight, 3.f));
	Frame->SetPadding(FMargin(24.f, 10.f));
	Frame->SetHorizontalAlignment(HAlign_Center);
	Frame->SetVerticalAlignment(VAlign_Center);
	WidgetTree->RootWidget = Frame;

	Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Label"));
	FRestaurantUIStyle::StyleText(Label, FontSize, true);
	Label->SetJustification(ETextJustify::Center);
	Label->SetText(PendingText);
	Frame->SetContent(Label);
}

AFoodThrowPrompt::AFoodThrowPrompt()
{
	PrimaryActorTick.bCanEverTick = false;
	Panel = CreateDefaultSubobject<UWidgetComponent>(TEXT("Panel"));
	RootComponent = Panel;
	Panel->SetWidgetSpace(EWidgetSpace::World); // VR 一定要用 World
	Panel->SetWidgetClass(UFoodThrowPromptWidget::StaticClass());
	Panel->SetDrawSize(UFoodThrowPromptWidget::DesignSize);
	Panel->SetPivot(FVector2D(0.5f, 0.5f));
	Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Panel->SetCastShadow(false);
	Panel->SetRelativeScale3D(FVector(WorldScale));
	SetActorHiddenInGame(true);
}

void AFoodThrowPrompt::ShowFor(const ACustomer* Customer, const FVector& ViewerLoc, bool bVR, bool bSplash)
{
	if (!IsValid(Customer))
	{
		HideNow();
		return;
	}
	const UFoodThrowConfig* Config = UFoodThrowConfig::Get();
	const FText& Wanted = bSplash ? (bVR ? Config->PromptSplashVR : Config->PromptSplashDesktop) : (bVR ? Config->PromptVR : Config->PromptDesktop);
	ShownText = Wanted;
	if (UFoodThrowPromptWidget* Widget = Cast<UFoodThrowPromptWidget>(Panel->GetUserWidgetObject()))
	{
		Widget->SetText(ShownText);
	}

	const FVector Head = Customer->HeadHitBox ? Customer->HeadHitBox->GetComponentLocation() : Customer->GetActorLocation();
	FVector ToHead = Head - ViewerLoc;
	ToHead.Z = 0.f;
	ToHead = ToHead.GetSafeNormal();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, ToHead);
	const FVector Pos = Head + Right * SideOffset + FVector(0.f, 0.f, UpOffset);
	SetActorLocationAndRotation(Pos, (ViewerLoc - Pos).Rotation());

	bShowing = true;
	SetActorHiddenInGame(false);
}

void AFoodThrowPrompt::HideNow()
{
	bShowing = false;
	SetActorHiddenInGame(true);
}
