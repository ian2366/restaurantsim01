#include "Systems/ServingSpot.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Systems/ItemNameLibrary.h"
#include "Systems/RestaurantDebug.h"

#define LOCTEXT_NAMESPACE "RestaurantServingSpot"

AServingSpot::AServingSpot()
{
	PrimaryActorTick.bCanEverTick = false;

	// 這個 Actor 的位置 = 桌面（Spawner 放在 TablePoint）
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	// 光線指的範圍：桌面上 50 x 50 cm、20 cm 高。只擋 Visibility（光線），不擋人和東西。
	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetupAttachment(RootComponent);
	Area->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
	Area->SetBoxExtent(FVector(25.f, 25.f, 10.f));
	Area->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Area->SetCollisionResponseToAllChannels(ECR_Ignore);
	Area->SetHiddenInGame(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	// 盤子＋菜：直徑 24 cm、高 6 cm，放在桌面上（圓柱的中心在一半高度）
	DishMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DishMesh"));
	DishMesh->SetupAttachment(RootComponent);
	DishMesh->SetRelativeLocation(FVector(0.f, 0.f, 3.f));
	DishMesh->SetRelativeScale3D(FVector(0.24f, 0.24f, 0.06f));
	DishMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DishMesh->SetVisibility(false);

	// 咖啡杯：直徑 8 cm、高 10 cm，放在菜的右邊
	CoffeeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CoffeeMesh"));
	CoffeeMesh->SetupAttachment(RootComponent);
	CoffeeMesh->SetRelativeLocation(FVector(0.f, 20.f, 5.f));
	CoffeeMesh->SetRelativeScale3D(FVector(0.08f, 0.08f, 0.1f));
	CoffeeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CoffeeMesh->SetVisibility(false);

	if (Cylinder.Succeeded())
	{
		DishMesh->SetStaticMesh(Cylinder.Object);
		CoffeeMesh->SetStaticMesh(Cylinder.Object);
	}
}

// ---------------------------------------------------------------- 客人

void AServingSpot::SetCustomer(ACustomer* InCustomer)
{
	if (Customer)
	{
		Customer->OnOrdered.RemoveDynamic(this, &AServingSpot::HandleOrdered);
		Customer->OnItemReceived.RemoveDynamic(this, &AServingSpot::HandleItemReceived);
		Customer->OnLeft.RemoveDynamic(this, &AServingSpot::HandleCustomerLeft);
	}

	ClearTable();
	Customer = InCustomer;

	if (Customer)
	{
		Customer->OnOrdered.AddDynamic(this, &AServingSpot::HandleOrdered);
		Customer->OnItemReceived.AddDynamic(this, &AServingSpot::HandleItemReceived);
		Customer->OnLeft.AddDynamic(this, &AServingSpot::HandleCustomerLeft);
	}
	UpdatePointerCollision();
}

void AServingSpot::HandleOrdered(ACustomer* InCustomer, ERestaurantItem Dish, bool bWantsCoffee)
{
	UpdatePointerCollision(); // 點好餐了，光線開始指得到桌面
}

void AServingSpot::HandleItemReceived(ACustomer* InCustomer, ERestaurantItem Item)
{
	if (InCustomer != Customer)
	{
		return; // 客人已經離開（例如吃飯時間設成 0）
	}

	// 收下的東西擺在桌上，讓玩家看到「菜放上去了」
	if (Item == ERestaurantItem::Coffee)
	{
		SetPlaceholderColor(CoffeeMesh, FLinearColor(0.25f, 0.12f, 0.05f)); // 咖啡色
		CoffeeMesh->SetVisibility(true);
	}
	else
	{
		// 替代品顏色：每道菜不一樣，等之後換成真的模型
		FLinearColor Color = FLinearColor::White;
		switch (Item)
		{
		case ERestaurantItem::EggFriedRice:     Color = FLinearColor(1.0f, 0.85f, 0.3f); break; // 黃
		case ERestaurantItem::BeefBrisketRice:  Color = FLinearColor(0.5f, 0.2f, 0.1f);  break; // 深褐
		case ERestaurantItem::SauceStirFryMeat: Color = FLinearColor(0.8f, 0.35f, 0.1f); break; // 橘
		case ERestaurantItem::Salad:            Color = FLinearColor(0.3f, 0.8f, 0.2f);  break; // 綠
		default: break;
		}
		SetPlaceholderColor(DishMesh, Color);
		DishMesh->SetVisibility(true);
	}
	UpdatePointerCollision(); // 開始吃了就關掉光線
}

void AServingSpot::HandleCustomerLeft(ACustomer* InCustomer, ECustomerLeaveReason Reason)
{
	if (InCustomer != Customer)
	{
		return;
	}
	SetCustomer(nullptr); // 菜收掉；吃完的話 Spawner 會在同一個位置放髒碗
}

void AServingSpot::ClearTable()
{
	DishMesh->SetVisibility(false);
	CoffeeMesh->SetVisibility(false);
}

void AServingSpot::UpdatePointerCollision()
{
	// 只有客人在等餐時光線才指得到；其他時候讓光線穿過去，才拿得到桌上的髒碗
	const bool bWaitingForFood = IsValid(Customer) && Customer->HasOrdered() && !Customer->IsEating() && !Customer->IsLeaving();
	Area->SetCollisionResponseToChannel(ECC_Visibility, bWaitingForFood ? ECR_Block : ECR_Ignore);
}

void AServingSpot::SetPlaceholderColor(UStaticMeshComponent* Mesh, const FLinearColor& Color)
{
	// 引擎內建形狀的材質有 Color 參數
	if (UMaterialInstanceDynamic* Material = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

// ---------------------------------------------------------------- 放東西

bool AServingSpot::CanPlaceItem(ERestaurantItem Item) const
{
	// 規則跟直接給客人一樣（客人的 CanInteract 已經排除空手、髒碗、乾淨的碗、打掃用具）
	return IsValid(Customer) && IRestaurantInteractable::Execute_CanInteract(Customer, nullptr, Item);
}

bool AServingSpot::PlaceItem(ERestaurantItem Item)
{
	if (!CanPlaceItem(Item))
	{
		return false;
	}
	RestaurantDebug::Print(FString::Printf(TEXT("Placed %s on table %d"),
		*UItemNameLibrary::GetItemCodeName(Item), Customer->GetTableNumber()), FColor::Silver);
	return Customer->ReceiveItem(Item);
}

FVector AServingSpot::GetPlaceLocation() const
{
	return DishMesh->GetComponentLocation();
}

// ---------------------------------------------------------------- alex 的互動介面

FText AServingSpot::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	return CanInteract_Implementation(InteractingPawn, HeldItem) ? LOCTEXT("Place", "放到桌上") : FText::GetEmpty();
}

bool AServingSpot::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	return CanPlaceItem(HeldItem);
}

ERestaurantItem AServingSpot::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	// 收下 → 手上變空；給錯 → 客人扣分離開，東西還在手上
	return PlaceItem(HeldItem) ? ERestaurantItem::None : HeldItem;
}

#undef LOCTEXT_NAMESPACE
