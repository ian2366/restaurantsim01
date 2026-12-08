#include "UI/CustomerUIComponent.h"

#include "UI/CustomerHealthBarWidget.h"
#include "UI/OrderCardWidget.h"
#include "UI/RestaurantUIStyle.h"
#include "Systems/Customer.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

UCustomerUIComponent::UCustomerUIComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork; // 客人和玩家都移動完了才轉向
	PrimaryComponentTick.bTickEvenWhenPaused = true;    // 暫停中也要面向玩家、動畫播完
	PrimaryComponentTick.bStartWithTickEnabled = true;
	bAutoActivate = true;
}

void UCustomerUIComponent::BeginPlay()
{
	Super::BeginPlay();

	ACustomer* Owner = Cast<ACustomer>(GetOwner());
	if (!Owner || !Owner->GetRootComponent())
	{
		UE_LOG(LogRestaurantUI, Warning, TEXT("CustomerUI: owner %s is not an ACustomer, disabled"), *GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
		return;
	}
	Customer = Owner;

	OrderCardPanel = CreatePanel(TEXT("KuoycOrderCard"), UOrderCardWidget::StaticClass(), UOrderCardWidget::DesignSize,
		FVector2D(0.5f, 1.f), OrderCardWorldWidth, /*bNoDepth*/ true);
	HealthBarPanel = CreatePanel(TEXT("KuoycHealthBar"), UCustomerHealthBarWidget::StaticClass(), UCustomerHealthBarWidget::DesignSize,
		FVector2D(0.5f, 0.5f), HealthBarWorldWidth * UCustomerHealthBarWidget::DesignSize.X / 200.f, // 外框 200 像素 → 整個 Widget
		 /*bNoDepth*/ false);
	if (OrderCardPanel)
	{
		OrderCardPanel->SetTranslucentSortPriority(102); // 跟其他客人的血條、氣泡重疊時畫在上面
	}

	if (UOrderCardWidget* Card = GetOrderCard())
	{
		Card->SetCustomer(Owner);
	}

	Owner->OnOrderExpanded.AddUniqueDynamic(this, &UCustomerUIComponent::HandleOrderExpanded);
	Owner->OnHealthChanged.AddUniqueDynamic(this, &UCustomerUIComponent::HandleHealthChanged);

	// 加上元件之前就已經展開／受傷的話（理論上不會，保險起見）
	if (Owner->IsOrderExpanded())
	{
		HandleOrderExpanded(Owner, true);
	}
	if (Owner->GetHealth() < Owner->MaxHealth)
	{
		HandleHealthChanged(Owner, Owner->GetHealth(), Owner->MaxHealth);
	}

	UE_LOG(LogRestaurantUI, Verbose, TEXT("CustomerUI: attached to %s"), *Owner->GetName());
}

void UCustomerUIComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ACustomer* Owner = Customer.Get())
	{
		Owner->OnOrderExpanded.RemoveDynamic(this, &UCustomerUIComponent::HandleOrderExpanded);
		Owner->OnHealthChanged.RemoveDynamic(this, &UCustomerUIComponent::HandleHealthChanged);
	}
	Super::EndPlay(EndPlayReason);
}

UWidgetComponent* UCustomerUIComponent::CreatePanel(const TCHAR* Name, TSubclassOf<UUserWidget> WidgetClass, const FVector2D& DrawSize,
	const FVector2D& Pivot, float WorldWidth, bool bNoDepth)
{
	AActor* Owner = GetOwner();
	UWidgetComponent* Panel = NewObject<UWidgetComponent>(Owner, MakeUniqueObjectName(Owner, UWidgetComponent::StaticClass(), Name), RF_Transient);
	FRestaurantUIStyle::SetupWorldWidget(Panel);
	Panel->SetPivot(Pivot);
	Panel->SetWidgetClass(WidgetClass);
	Panel->SetDrawSize(DrawSize);
	Panel->SetupAttachment(Owner->GetRootComponent());
	Panel->SetRelativeScale3D(FVector(WorldWidth / FMath::Max(DrawSize.X, 1.f))); // 1 像素 = 1 cm × 縮放
	Panel->SetUsingAbsoluteRotation(true); // 每幀自己轉向玩家、自己算位置，不跟著客人轉
	Panel->SetVisibility(false);
	if (bNoDepth)
	{
		if (UMaterialInterface* NoDepth = FRestaurantUIStyle::GetNoDepthWidgetMaterial())
		{
			Panel->SetMaterial(0, NoDepth);
		}
	}
	Panel->RegisterComponent();
	Owner->AddInstanceComponent(Panel);
	Panel->InitWidget(); // 馬上建立 UserWidget，綁定前就能拿到
	return Panel;
}

UOrderCardWidget* UCustomerUIComponent::GetOrderCard() const
{
	return OrderCardPanel ? Cast<UOrderCardWidget>(OrderCardPanel->GetUserWidgetObject()) : nullptr;
}

UCustomerHealthBarWidget* UCustomerUIComponent::GetHealthBar() const
{
	return HealthBarPanel ? Cast<UCustomerHealthBarWidget>(HealthBarPanel->GetUserWidgetObject()) : nullptr;
}

void UCustomerUIComponent::HandleOrderExpanded(ACustomer* InCustomer, bool bExpanded)
{
	if (bOrderShown == bExpanded || !OrderCardPanel)
	{
		return;
	}
	bOrderShown = bExpanded;
	OrderCardPanel->SetVisibility(bExpanded);
	if (bExpanded)
	{
		if (UOrderCardWidget* Card = GetOrderCard())
		{
			Card->SetCustomer(InCustomer);
			Card->PlayOpen();
		}
		UpdatePlacement();
		OrderCardPanel->RequestRedraw();
	}

	ACustomer* C = Customer.Get();
	UE_LOG(LogRestaurantUI, Log, TEXT("OrderCard: %s table %d %s (%s)"),
		*GetNameSafe(C), C ? C->GetTableNumber() : 0, bExpanded ? TEXT("expanded") : TEXT("collapsed"),
		C ? *C->GetOrderText().ToString() : TEXT(""));
}

void UCustomerUIComponent::HandleHealthChanged(ACustomer* InCustomer, float Health, float MaxHealth)
{
	if (!HealthBarPanel)
	{
		return;
	}
	const float Ratio = MaxHealth > 0.f ? Health / MaxHealth : 0.f;

	// 第一次受傷才顯示（滿血不顯示）
	if (!bHealthShown)
	{
		if (Ratio >= 1.f)
		{
			return;
		}
		bHealthShown = true;
		HealthBarPanel->SetVisibility(true);
		if (UCustomerHealthBarWidget* Bar = GetHealthBar())
		{
			Bar->SetHealth(1.f, false); // 從滿血開始扣，才看得到殘影
		}
		UpdatePlacement();
	}

	if (UCustomerHealthBarWidget* Bar = GetHealthBar())
	{
		Bar->SetHealth(Ratio, true);
	}
	HealthBarPanel->RequestRedraw();

	UE_LOG(LogRestaurantUI, Log, TEXT("HealthBar: %s %.0f / %.0f%s"),
		*GetNameSafe(InCustomer), Health, MaxHealth, Health <= 0.f ? TEXT(" (knocked out)") : TEXT(""));
}

void UCustomerUIComponent::UpdatePlacement()
{
	UCameraComponent* Camera = PlayerCamera.Get();
	if (!Camera)
	{
		APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
		Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
		PlayerCamera = Camera;
	}

	FVector ViewLocation;
	if (Camera)
	{
		ViewLocation = Camera->GetComponentLocation();
	}
	else if (APlayerCameraManager* Manager = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		ViewLocation = Manager->GetCameraLocation();
	}
	else
	{
		return;
	}

	// 隨距離放大：遠的時候字在眼睛裡一樣大
	const AActor* Owner = GetOwner();
	const float Distance = Owner ? FVector::Dist(ViewLocation, Owner->GetActorLocation()) : 0.f;
	const float DistanceScale = FMath::Clamp(Distance / FMath::Max(ReadableDistance, 1.f), 1.f, FMath::Max(MaxDistanceScale, 1.f));

	// 兩個都靠點單的寬度決定往右推多少，放大時才會一直對齊、不會蓋到客人
	const float ExtraSide = OrderCardWorldWidth * (DistanceScale - 1.f) * 0.5f;
	PlacePanel(OrderCardPanel, OrderCardOffset + FVector(0.f, ExtraSide, 0.f), OrderCardWorldWidth, DistanceScale, ViewLocation);
	PlacePanel(HealthBarPanel, HealthBarOffset + FVector(0.f, ExtraSide, 0.f), HealthBarWorldWidth, DistanceScale, ViewLocation);
}

void UCustomerUIComponent::PlacePanel(UWidgetComponent* Panel, const FVector& Offset, float WorldWidth, float DistanceScale, const FVector& ViewLocation) const
{
	const AActor* Owner = GetOwner();
	if (!Panel || !Panel->IsVisible() || !Owner)
	{
		return;
	}

	// 以玩家的視角算方向（只看水平面）：X 朝玩家、Y 玩家的右邊、Z 上方
	const FVector Base = Owner->GetActorLocation();
	FVector ToViewer = ViewLocation - Base;
	ToViewer.Z = 0.f;
	if (!ToViewer.Normalize())
	{
		ToViewer = Owner->GetActorForwardVector();
	}
	const FVector ViewerForward = -ToViewer;                                        // 玩家看向客人的方向
	const FVector ViewerRight = FVector::CrossProduct(FVector::UpVector, ViewerForward); // UE：Right = Up × Forward
	const FVector Location = Base + ToViewer * Offset.X + ViewerRight * Offset.Y + FVector::UpVector * Offset.Z;

	// Widget 的正面是 +X：讓 +X 指向玩家的眼睛
	const FVector ToEye = ViewLocation - Location;
	Panel->SetWorldLocationAndRotation(Location, ToEye.IsNearlyZero() ? Panel->GetComponentRotation() : ToEye.Rotation());

	// 1 像素 = 1 cm × 縮放。血條的 WorldWidth 量到外框（200 像素），點單量到整個 Widget
	const float DrawWidth = Panel == HealthBarPanel ? 200.f : FMath::Max(Panel->GetDrawSize().X, 1.f);
	Panel->SetWorldScale3D(FVector(WorldWidth / DrawWidth * DistanceScale));
}

void UCustomerUIComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bOrderShown && !bHealthShown)
	{
		return;
	}

	UpdatePlacement();

	if (bOrderShown)
	{
		if (UOrderCardWidget* Card = GetOrderCard(); Card && Card->TickCard(DeltaTime))
		{
			OrderCardPanel->RequestRedraw();
		}
	}
	if (bHealthShown)
	{
		if (UCustomerHealthBarWidget* Bar = GetHealthBar(); Bar && Bar->TickBar(DeltaTime))
		{
			HealthBarPanel->RequestRedraw();
		}
	}
}
