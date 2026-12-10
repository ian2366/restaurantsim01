#include "UI/RecipeBoardActor.h"

#include "UI/RecipeBoardWidget.h"
#include "UI/RestaurantUIStyle.h"

#include "Components/WidgetComponent.h"

namespace RecipeBoardActor
{
	constexpr float RedrawDuration = 8.f; // 開始後 8 秒內每 0.5 秒重畫一次，等圖示貼圖載入完整解析度
	constexpr float RedrawInterval = 0.5f;
}

const TCHAR* ARestaurantRecipeBoardActor::DefaultMapName = TEXT("L_Restaurant");

ARestaurantRecipeBoardActor::ARestaurantRecipeBoardActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	SetCanBeDamaged(false);
	bReplicates = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Board = CreateDefaultSubobject<UWidgetComponent>(TEXT("Board"));
	Board->SetupAttachment(Root);
	FRestaurantUIStyle::SetupWorldWidget(Board);
	Board->SetBlendMode(EWidgetBlendMode::Masked); // 掛在牆上不需要半透明；半透明的深色底在亮的場景裡會被沖淡
	Board->SetWidgetClass(URecipeBoardWidget::StaticClass());
	Board->SetDrawSize(URecipeBoardWidget::DesignSize);
	Board->SetTranslucentSortPriority(10); // 掛在牆上，比客人頭上的氣泡、HUD 低
	ApplyScale();
}

FTransform ARestaurantRecipeBoardActor::GetDefaultTransform()
{
	// 後牆內側 y = 987，離牆 2 cm；置物架 x 749～1050、頂端 z 202，圖的中心放在架子正上方
	// Widget 正面是 +X，轉 -90° 讓正面朝 -Y（櫃台、玩家那邊）
	return FTransform(FRotator(0.f, -90.f, 0.f), FVector(900.f, 985.f, 250.f));
}

void ARestaurantRecipeBoardActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyScale(); // 在編輯器改 BoardWorldWidth 時馬上看到大小
}

void ARestaurantRecipeBoardActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyScale();
	RedrawTimeLeft = RecipeBoardActor::RedrawDuration;
	RedrawAccumulator = RecipeBoardActor::RedrawInterval; // 第一個 Tick 就畫
	UE_LOG(LogRestaurantUI, Log, TEXT("RecipeBoard: %s at %s, %.0f cm wide"), *GetName(),
		*GetActorLocation().ToCompactString(), BoardWorldWidth);
}

void ARestaurantRecipeBoardActor::ApplyScale()
{
	if (Board)
	{
		const float Scale = BoardWorldWidth / URecipeBoardWidget::DesignSize.X; // cm / 像素
		Board->SetRelativeScale3D(FVector(1.f, Scale, Scale));
	}
}

void ARestaurantRecipeBoardActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	RedrawAccumulator += DeltaSeconds;
	if (RedrawAccumulator >= RecipeBoardActor::RedrawInterval)
	{
		RedrawAccumulator = 0.f;
		Board->RequestRedraw();
	}

	RedrawTimeLeft -= DeltaSeconds;
	if (RedrawTimeLeft <= 0.f)
	{
		Board->RequestRedraw();
		SetActorTickEnabled(false); // 內容不會變，之後不用再畫
	}
}
