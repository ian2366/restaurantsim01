#include "Systems/Customer.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/PackageName.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Core/RestaurantRecipeLibrary.h"
#include "Systems/BloodStainPenaltyComponent.h"
#include "Systems/ItemNameLibrary.h"
#include "Systems/OrderBubbleWidget.h"
#include "Systems/OrderSubsystem.h"
#include "Systems/RestaurantDebug.h"
#include "Systems/RestaurantLevelSubsystem.h"

#define LOCTEXT_NAMESPACE "RestaurantCustomer"

ACustomer::ACustomer()
{
	// 狀態用計時器切換；Tick 用來移動和讓氣泡轉向玩家
	PrimaryActorTick.bCanEverTick = true;

	// alex 的右手光線用 Visibility 通道找互動目標，但 Pawn 的膠囊預設會讓 Visibility 穿過去 → 改成擋住
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	OrderBubble = CreateDefaultSubobject<UWidgetComponent>(TEXT("OrderBubble"));
	OrderBubble->SetupAttachment(RootComponent);
	OrderBubble->SetRelativeLocation(FVector(0.f, 0.f, 140.f)); // 頭頂上方
	OrderBubble->SetRelativeScale3D(FVector(0.2f));
	OrderBubble->SetWidgetSpace(EWidgetSpace::World);           // VR 一定要用 World，Screen 在頭盔裡會錯
	OrderBubble->SetDrawAtDesiredSize(true);                     // 大小配合文字
	OrderBubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OrderBubble->SetVisibility(false);                           // 點餐前先藏起來

	// 頭的碰撞球（見 Customer.h）。頭半徑約 20 cm；位置在 BeginPlay 的 PlaceHeadHitBox 算
	HeadHitBox = CreateDefaultSubobject<USphereComponent>(TEXT("HeadHitBox"));
	HeadHitBox->SetupAttachment(GetMesh(), TEXT("head"));
	HeadHitBox->SetUsingAbsoluteScale(true); // rayyo 的 head 骨頭帶 100 倍縮放，不能跟著放大（會變成 20 公尺的球）
	HeadHitBox->InitSphereRadius(20.f);
	HeadHitBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HeadHitBox->SetCollisionObjectType(ECC_Pawn);
	HeadHitBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	HeadHitBox->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap); // 拳頭的球是 WorldDynamic
	HeadHitBox->SetGenerateOverlapEvents(true);
	HeadHitBox->SetCanEverAffectNavigation(false);

	// rayyo 的男女客人模型（#50）：資源存在才載入，還沒進 main 的時候不會噴錯
	static const TCHAR* BodyMeshPaths[] = {
		TEXT("/Game/Art/Characters/Customer/SK_Customer.SK_Customer"),
		TEXT("/Game/Art/Characters/Customer/SK_Customer_F.SK_Customer_F"),
	};
	for (const TCHAR* Path : BodyMeshPaths)
	{
		if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(FString(Path))))
		{
			if (USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, Path))
			{
				BodyMeshes.Add(Body);
			}
		}
	}
}

void ACustomer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateMovement(DeltaSeconds);
	FaceBubbleToPlayer();
}

void ACustomer::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	ExitLocation = GetActorLocation(); // 生成的位置 = 門口

	// 隨機男女（rayyo：SK_Customer、SK_Customer_F）。要在套顏色之前換
	if (BodyMeshes.Num() > 0)
	{
		if (USkeletalMesh* Body = BodyMeshes[FMath::RandRange(0, BodyMeshes.Num() - 1)])
		{
			GetMesh()->SetSkeletalMeshAsset(Body);
		}
	}
	PlaceHeadHitBox();

	// 隨機身體顏色（rayyo：MI_Customer_A～D）
	if (BodyMaterials.Num() > 0)
	{
		if (UMaterialInterface* Body = BodyMaterials[FMath::RandRange(0, BodyMaterials.Num() - 1)])
		{
			GetMesh()->SetMaterial(0, Body);
		}
	}

	// 移動由我們自己滑過去，不用角色移動元件的重力和碰撞（不然會被別的客人、桌子卡住）
	GetCharacterMovement()->DisableMovement();
}

// ---------------------------------------------------------------- 頭上氣泡

void ACustomer::ShowOrderBubble()
{
	UOrderBubbleWidget* Bubble = Cast<UOrderBubbleWidget>(OrderBubble->GetUserWidgetObject());
	if (!Bubble)
	{
		UE_LOG(LogTemp, Warning, TEXT("Customer %s: OrderBubble Widget Class is not set, or its parent class is not OrderBubbleWidget"), *GetName());
		return;
	}

	// 企劃：頭上氣泡顯示要的餐點，有點咖啡就加上「+ 咖啡」
	Bubble->SetOrderText(GetOrderText());

	OrderBubble->SetVisibility(true);
	FaceBubbleToPlayer();
}

void ACustomer::HideOrderBubble()
{
	OrderBubble->SetVisibility(false);
}

FText ACustomer::GetOrderText() const
{
	if (!HasOrdered())
	{
		return FText::GetEmpty();
	}
	return bWantsCoffee
		? FText::Format(LOCTEXT("OrderWithCoffee", "{0} + {1}"), OrderedDishName, UItemNameLibrary::GetItemDisplayName(ERestaurantItem::Coffee))
		: OrderedDishName;
}

void ACustomer::FaceBubbleToPlayer()
{
	if (!OrderBubble->IsVisible())
	{
		return;
	}
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}

	// 只轉左右（Yaw），文字保持直立，玩家抬頭低頭時不會歪掉
	FVector ToCamera = Camera->GetCameraLocation() - OrderBubble->GetComponentLocation();
	ToCamera.Z = 0.f;
	if (!ToCamera.IsNearlyZero())
	{
		OrderBubble->SetWorldRotation(ToCamera.Rotation());
	}
}

// ---------------------------------------------------------------- 到店、入座、點餐

void ACustomer::StartWaiting()
{
	if (bLeaving || bWaiting)
	{
		return;
	}
	bWaiting = true;
	RestaurantDebug::Print(FString::Printf(TEXT("%s arrived"), *GetName()));
	SetMood(ECustomerMood::Green); // 企劃：排隊時計時也在跑，到紅燈就離開
}

void ACustomer::StartOrder(int32 InSeatIndex)
{
	if (bLeaving)
	{
		return;
	}
	SeatIndex = InSeatIndex;
	bSeated = true;
	bWaiting = true;
	RestaurantDebug::Print(FString::Printf(TEXT("%s sat at table %d"), *GetName(), GetTableNumber()));

	// 企劃：入座後排隊的耐心就結束了。先回到綠燈、暫停計時，等 OrderDelay 秒再點餐。
	SetMood(ECustomerMood::Green, /*bStartTimer=*/false);

	if (bMoving)
	{
		bOrderWhenArrived = true; // 還在走去座位：坐下了才開始算
		return;
	}
	BeginOrderDelay();
}

void ACustomer::BeginOrderDelay()
{
	if (bLeaving)
	{
		return;
	}
	if (OrderDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(OrderTimer, this, &ACustomer::PlaceOrder, OrderDelay, false);
	}
	else
	{
		PlaceOrder();
	}
}

void ACustomer::PlaceOrder()
{
	if (bLeaving)
	{
		return;
	}

	// 配方是 alex 的 URestaurantRecipeLibrary（照 docs/PLAN.md 的 4 道菜）
	const TArray<FRestaurantRecipe> Recipes = URestaurantRecipeLibrary::GetAllRecipes();
	if (Recipes.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Customer %s: no recipes in URestaurantRecipeLibrary"), *GetName());
		return;
	}

	OrderedDish = Recipes[FMath::RandRange(0, Recipes.Num() - 1)].Dish;
	OrderedDishName = UItemNameLibrary::GetItemDisplayName(OrderedDish);
	bWantsCoffee = FMath::RandBool();
	bDishDelivered = false;
	bCoffeeDelivered = !bWantsCoffee; // 不要咖啡就當作已經給了

	// 點餐單夾到點餐架上
	if (UOrderSubsystem* Orders = GetWorld()->GetSubsystem<UOrderSubsystem>())
	{
		Orders->AddOrder(this);
	}
	RestaurantDebug::Print(FString::Printf(TEXT("Table %d ordered %s%s"), GetTableNumber(),
		*UItemNameLibrary::GetItemCodeName(OrderedDish), bWantsCoffee ? TEXT(" + Coffee") : TEXT("")), FColor::Green);
	OnOrdered.Broadcast(this, OrderedDish, bWantsCoffee);
	ShowOrderBubble();

	// 企劃：點完餐開始「等餐的耐心」，重新從綠燈算
	SetMood(ECustomerMood::Green);
}

// ---------------------------------------------------------------- 移動（滑過去）

void ACustomer::MoveToSpot_Implementation(AActor* Spot)
{
	if (!Spot || bLeaving)
	{
		return;
	}
	// Target Point 的位置 = 客人身體（膠囊）中心，跟 UE 的 PlayerStart 一樣。
	// 排隊點和座位點都放在「站著」的身體中心高度（離地約 90 cm）：
	// rayyo 的坐下動畫會自己把身體降到凳子高度（66 cm），膠囊不用跟著降。
	MoveToLocation(Spot->GetActorLocation(), Spot->GetActorRotation(), /*bUseFinalRotation=*/true);
}

void ACustomer::MoveToLocation(const FVector& Location, const FRotator& FinalRotation, bool bUseFinalRotation)
{
	MoveTarget = Location;
	MoveHoldTime = 0.f;
	MoveFinalRotation = FRotator(0.f, FinalRotation.Yaw, 0.f);
	bHasFinalRotation = bUseFinalRotation;
	bMoving = true;

	if (WalkSpeed <= 0.f)
	{
		// 不走：瞬間移動
		SetActorLocation(MoveTarget);
		if (bHasFinalRotation)
		{
			SetActorRotation(MoveFinalRotation);
		}
		bMoving = false;
		OnArrived();
	}
}

void ACustomer::UpdateMovement(float DeltaSeconds)
{
	if (!bMoving)
	{
		return;
	}

	// 0. 先在原地站起來（IsMoving 已經是 true，動畫藍圖播 A_StandUp），站好才開始走
	if (MoveHoldTime > 0.f)
	{
		MoveHoldTime -= DeltaSeconds;
		return;
	}

	FVector Location = GetActorLocation();
	FRotator Rotation = GetActorRotation();

	// 1. 還沒到：一邊轉向前進方向，一邊等速滑過去
	if (!Location.Equals(MoveTarget, 1.f))
	{
		const FVector Flat(MoveTarget.X - Location.X, MoveTarget.Y - Location.Y, 0.f);
		if (!Flat.IsNearlyZero())
		{
			Rotation = FMath::RInterpConstantTo(Rotation, FRotator(0.f, Flat.Rotation().Yaw, 0.f), DeltaSeconds, TurnSpeed);
		}
		Location = FMath::VInterpConstantTo(Location, MoveTarget, DeltaSeconds, WalkSpeed);
		SetActorLocationAndRotation(Location, Rotation);
		return;
	}

	// 2. 到了：轉向座位／排隊點的方向
	if (bHasFinalRotation && !Rotation.Equals(MoveFinalRotation, 1.f))
	{
		SetActorRotation(FMath::RInterpConstantTo(Rotation, MoveFinalRotation, DeltaSeconds, TurnSpeed));
		return;
	}
	if (bHasFinalRotation)
	{
		SetActorRotation(MoveFinalRotation);
	}

	bMoving = false;
	OnArrived();
}

void ACustomer::OnArrived()
{
	if (bDestroyWhenArrived)
	{
		Destroy(); // 走到門口了
		return;
	}
	if (bOrderWhenArrived)
	{
		bOrderWhenArrived = false;
		BeginOrderDelay(); // 坐下了，等 OrderDelay 秒點餐
	}
}

// ---------------------------------------------------------------- 心情（綠→黃→紅）

void ACustomer::SetMood(ECustomerMood NewMood, bool bStartTimer)
{
	if (NewMood != Mood)
	{
		RestaurantDebug::Print(FString::Printf(TEXT("%s mood -> %s (%s)"), *GetName(),
			*UEnum::GetDisplayValueAsText(NewMood).ToString(), bSeated ? TEXT("seated") : TEXT("in queue")),
			NewMood == ECustomerMood::Red ? FColor::Red : (NewMood == ECustomerMood::Yellow ? FColor::Yellow : FColor::Green));
	}
	Mood = NewMood;
	OnMoodChanged.Broadcast(this, Mood);

	FTimerManager& Timers = GetWorldTimerManager();
	Timers.ClearTimer(MoodTimer);
	if (!bStartTimer)
	{
		return;
	}

	switch (Mood)
	{
	case ECustomerMood::Green:
		Timers.SetTimer(MoodTimer, this, &ACustomer::OnMoodTimerElapsed, GreenDuration, false);
		break;
	case ECustomerMood::Yellow:
		Timers.SetTimer(MoodTimer, this, &ACustomer::OnMoodTimerElapsed, YellowDuration, false);
		break;
	case ECustomerMood::Red:
		Leave(ECustomerLeaveReason::RanOutOfPatience); // 企劃：紅 = 離開餐廳
		break;
	}
}

float ACustomer::GetMoodTimeRemaining() const
{
	if (bLeaving)
	{
		return 0.f;
	}
	const float Remaining = GetWorldTimerManager().GetTimerRemaining(MoodTimer);
	if (Remaining >= 0.f)
	{
		return Remaining; // 正在計時
	}
	// 計時暫停中（剛入座還沒點餐、正在吃）：目前燈號是滿的
	return Mood == ECustomerMood::Green ? GreenDuration : (Mood == ECustomerMood::Yellow ? YellowDuration : 0.f);
}

float ACustomer::GetRemainingPatience() const
{
	switch (Mood)
	{
	case ECustomerMood::Green:  return GetMoodTimeRemaining() + YellowDuration;
	case ECustomerMood::Yellow: return GetMoodTimeRemaining();
	default:                    return 0.f;
	}
}

float ACustomer::GetPatienceRatio() const
{
	const float Total = GreenDuration + YellowDuration;
	return Total > 0.f ? FMath::Clamp(GetRemainingPatience() / Total, 0.f, 1.f) : 0.f;
}

void ACustomer::ScalePatience(float Factor)
{
	FTimerManager& Timers = GetWorldTimerManager();
	if (bLeaving || bDead || !Timers.IsTimerActive(MoodTimer))
	{
		return; // 沒在倒數（剛入座還沒點餐、正在吃）或已經要走了：耐心不變
	}

	const float Before = GetRemainingPatience();
	const float After = Before * FMath::Max(Factor, 0.f);
	RestaurantDebug::Print(FString::Printf(TEXT("%s patience x%.2f: %.1f -> %.1f s"), *GetName(), Factor, Before, After), FColor::Orange);

	if (After <= KINDA_SMALL_NUMBER)
	{
		SetMood(ECustomerMood::Red); // 紅燈離開，跟耐心用完一樣
		return;
	}

	const ECustomerMood NewMood = After > YellowDuration ? ECustomerMood::Green : ECustomerMood::Yellow;
	if (NewMood != Mood)
	{
		SetMood(NewMood); // 燈號有變才廣播（同燈號再廣播會重播 kuoyc 的不耐煩音效）
	}
	const float MoodTime = NewMood == ECustomerMood::Green ? After - YellowDuration : After;
	Timers.SetTimer(MoodTimer, this, &ACustomer::OnMoodTimerElapsed, MoodTime, false);
}

void ACustomer::OnMoodTimerElapsed()
{
	if (Mood == ECustomerMood::Green)
	{
		SetMood(ECustomerMood::Yellow);
	}
	else if (Mood == ECustomerMood::Yellow)
	{
		SetMood(ECustomerMood::Red);
	}
}

// ---------------------------------------------------------------- 收東西

bool ACustomer::IsWaitingForFood() const
{
	return !bLeaving && !bEating && bSeated && HasOrdered();
}

void ACustomer::SendAway(bool bAngry)
{
	if (bLeaving)
	{
		return;
	}
	if (bAngry)
	{
		SetMood(ECustomerMood::Red, /*bStartTimer=*/false); // 變紅燈（UI 看得到生氣），不走「紅燈離開 -25」那條路
	}
	Leave(ECustomerLeaveReason::Closed); // 走回門口消失；Closed 不扣分、不算統計
}

bool ACustomer::ReceiveItem(ERestaurantItem Item)
{
	if (!IsWaitingForFood() || Item == ERestaurantItem::None)
	{
		return false; // 排隊中、還沒點餐、正在吃、正在離開、空手：不收，也不算給錯
	}

	bool bCorrect = false;
	if (Item == OrderedDish && !bDishDelivered)
	{
		bDishDelivered = true;
		bCorrect = true;
	}
	else if (Item == ERestaurantItem::Coffee && bWantsCoffee && !bCoffeeDelivered)
	{
		bCoffeeDelivered = true;
		bCorrect = true;
	}

	if (!bCorrect)
	{
		RestaurantDebug::Print(FString::Printf(TEXT("Table %d got WRONG item %s"), GetTableNumber(),
			*UItemNameLibrary::GetItemCodeName(Item)), FColor::Red);
		ReportFailed(ECustomerLeaveReason::WrongItem); // 企劃：給錯食物 -25
		if (bLeaveOnWrongItem)
		{
			Leave(ECustomerLeaveReason::WrongItem);
		}
		return false;
	}

	RestaurantDebug::Print(FString::Printf(TEXT("Table %d got %s"), GetTableNumber(),
		*UItemNameLibrary::GetItemCodeName(Item)), FColor::Green);

	// 企劃：點咖啡的客人，菜和咖啡兩樣都給了才算完成
	if (bDishDelivered && bCoffeeDelivered)
	{
		StartEating();
	}
	OnItemReceived.Broadcast(this, Item); // 在 StartEating 之後：上菜點收到時 IsEating() 已經是對的
	return true;
}

// ---------------------------------------------------------------- 吃飯

void ACustomer::StartEating()
{
	if (bLeaving || bEating)
	{
		return;
	}
	bEating = true;

	// 餐點到齊：不再不耐煩、氣泡和展開的點單收起來、點餐單拿掉，馬上 +5（吃到一半關卡結束也算分）
	GetWorldTimerManager().ClearTimer(MoodTimer);
	HideOrderBubble();
	SetOrderExpanded(false);
	if (UOrderSubsystem* Orders = GetWorld()->GetSubsystem<UOrderSubsystem>())
	{
		Orders->RemoveOrder(this);
	}
	ReportServed();
	RestaurantDebug::Print(FString::Printf(TEXT("Table %d eating for %.0f s"), GetTableNumber(), EatDuration), FColor::Green);

	PlayEat();

	if (EatDuration > 0.f)
	{
		GetWorldTimerManager().SetTimer(EatTimer, this, &ACustomer::FinishEating, EatDuration, false);
	}
	else
	{
		FinishEating();
	}
}

void ACustomer::FinishEating()
{
	Leave(ECustomerLeaveReason::Served); // 吃完離開 → 座位馬上空出來
}

void ACustomer::PlayEat_Implementation()
{
}

// ---------------------------------------------------------------- alex 的互動介面

FText ACustomer::GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	return CanInteract_Implementation(InteractingPawn, HeldItem) ? LOCTEXT("Give", "給予") : FText::GetEmpty();
}

bool ACustomer::CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const
{
	// 坐下並且點好餐、還沒開始吃才收東西。髒碗、乾淨的碗、打掃用具不算「食物」，不能給客人。
	return IsWaitingForFood()
		&& HeldItem != ERestaurantItem::None
		&& HeldItem != ERestaurantItem::DirtyBowl
		&& HeldItem != ERestaurantItem::CleanBowl
		&& HeldItem != ERestaurantItem::CleaningTool;
}

ERestaurantItem ACustomer::Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem)
{
	if (!CanInteract_Implementation(InteractingPawn, HeldItem))
	{
		return HeldItem; // 不能給：手上的東西不變
	}
	// 收下 → 手上變空；給錯 → 客人不收（扣分、離開），東西還在手上
	return ReceiveItem(HeldItem) ? ERestaurantItem::None : HeldItem;
}

// ---------------------------------------------------------------- alex 的凝視介面（展開完整點單）

bool ACustomer::CanGaze_Implementation(APawn* Viewer) const
{
	// 入座點好餐、還沒開始吃才有點單可以看
	return IsWaitingForFood();
}

FText ACustomer::GetGazeText_Implementation(APawn* Viewer) const
{
	return LOCTEXT("ViewOrder", "查看點單");
}

void ACustomer::OnGazeTriggered_Implementation(APawn* Viewer)
{
	SetOrderExpanded(true);
}

void ACustomer::OnGazeEnd_Implementation(APawn* Viewer)
{
	SetOrderExpanded(false); // 視線移開就收起
}

void ACustomer::SetOrderExpanded(bool bExpanded)
{
	if (bExpanded && !CanGaze_Implementation(nullptr))
	{
		return;
	}
	if (bOrderExpanded == bExpanded)
	{
		return;
	}
	bOrderExpanded = bExpanded;
	if (bExpanded)
	{
		RestaurantDebug::Print(FString::Printf(TEXT("Table %d order: %s (patience %.0f s)"), GetTableNumber(),
			*GetOrderText().ToString(), GetRemainingPatience()), FColor::Cyan);
	}
	OnOrderExpanded.Broadcast(this, bExpanded);
}

// ---------------------------------------------------------------- 受傷、離開

float ACustomer::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (bLeaving || Applied <= 0.f)
	{
		return Applied;
	}

	Health = FMath::Max(Health - Applied, 0.f);
	RestaurantDebug::Print(FString::Printf(TEXT("%s hit, health %.0f"), *GetName(), Health), FColor::Red);
	PlayHit(GetHitLocation(DamageCauser), DamageCauser);
	OnHealthChanged.Broadcast(this, Health, MaxHealth);

	if (Health <= 0.f)
	{
		Die();
	}
	return Applied;
}

FVector ACustomer::GetHitLocation(const AActor* DamageCauser) const
{
	// 膠囊表面朝向出拳的人那一側，胸口高度
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Center = GetActorLocation();
	FVector Direction = DamageCauser ? DamageCauser->GetActorLocation() - Center : FVector::ZeroVector;
	Direction.Z = 0.f;
	if (!Direction.Normalize())
	{
		Direction = GetActorForwardVector();
	}
	return Center + Direction * Capsule->GetScaledCapsuleRadius()
		+ FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() * 0.4f);
}

void ACustomer::PlayHit_Implementation(FVector HitLocation, AActor* DamageCauser)
{
}

void ACustomer::PlaceHeadHitBox()
{
	// head 骨頭的 -Y 朝上（rayyo 的骨架），頭的中心在骨頭上方約 21 cm。
	// 骨頭帶縮放（100 倍）時，相對位置也會被放大 → 先除掉骨頭的縮放，換模型或縮放改了也一樣準
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body->DoesSocketExist(TEXT("head")))
	{
		// 沒有 head 骨頭（換了別的模型）：放在膠囊上半部，至少站著時打得到頭
		HeadHitBox->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform);
		HeadHitBox->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
		return;
	}
	const float BoneScale = Body->GetSocketTransform(TEXT("head"), RTS_Component).GetScale3D().GetAbsMax();
	HeadHitBox->SetRelativeLocation(FVector(0.f, -21.f / FMath::Max(BoneScale, UE_KINDA_SMALL_NUMBER), 0.f));
}

void ACustomer::Die()
{
	// 倒地：停在原地、關掉碰撞（光線、凝視、拳頭都打不到了），過 DeathDelay 秒再消失（見 PlayLeave）
	bDead = true;
	bMoving = false;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadHitBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 企劃：打死客人地上留血漬，不扣店家分數。
	if (BloodStainClass)
	{
		FVector FloorLocation = GetActorLocation();
		FloorLocation.Z -= GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		AActor* Stain = GetWorld()->SpawnActor<AActor>(BloodStainClass, FloorLocation, FRotator::ZeroRotator);
		BloodStain = Stain; // Spawner 在 Leave(Killed) 時讀：凳子上有番茄醬 → 清乾淨才讓下一位入座（#44）
		// 企劃（#4）：血漬 BloodStainPenaltyDelay 秒沒清 → 扣分。計時器掛在血漬上，血漬清乾淨就停止。
		UBloodStainPenaltyComponent::AttachTo(Stain, BloodStainPenaltyDelay, BloodStainPenalty);
	}
	Leave(ECustomerLeaveReason::Killed);
}

void ACustomer::ReportServed() const
{
	if (URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>())
	{
		Level->ReportCustomerServed(); // GameMode +5
	}
}

void ACustomer::ReportFailed(ECustomerLeaveReason Reason) const
{
	if (URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>())
	{
		Level->ReportCustomerFailed(Reason); // GameMode -25，結算統計 +1
	}
}

void ACustomer::ReportKilled() const
{
	if (URestaurantLevelSubsystem* Level = GetWorld()->GetSubsystem<URestaurantLevelSubsystem>())
	{
		Level->ReportCustomerKilled(); // 不扣分，結算統計 +1
	}
}

void ACustomer::Leave(ECustomerLeaveReason Reason)
{
	if (bLeaving)
	{
		return;
	}
	bLeaving = true;
	GetWorldTimerManager().ClearTimer(MoodTimer);
	GetWorldTimerManager().ClearTimer(OrderTimer);
	GetWorldTimerManager().ClearTimer(EatTimer);
	HideOrderBubble();
	SetOrderExpanded(false);
	RestaurantDebug::Print(FString::Printf(TEXT("%s left: %s"), *GetName(), *UEnum::GetDisplayValueAsText(Reason).ToString()), FColor::Orange);

	// 點餐單從點餐架拿掉
	if (UOrderSubsystem* Orders = GetWorld()->GetSubsystem<UOrderSubsystem>())
	{
		Orders->RemoveOrder(this);
	}

	if (Reason == ECustomerLeaveReason::RanOutOfPatience)
	{
		ReportFailed(Reason); // -25（排隊中等到紅燈也算）
	}
	else if (Reason == ECustomerLeaveReason::Killed)
	{
		ReportKilled(); // 不扣分，只記在結算統計
	}
	// Served 在開始吃的時候已經 +5；WrongItem 已在 ReceiveItem 扣過分。

	OnLeft.Broadcast(this, Reason);
	PlayLeave(Reason);
}

void ACustomer::PlayLeave_Implementation(ECustomerLeaveReason Reason)
{
	if (Reason == ECustomerLeaveReason::Killed)
	{
		// 被打倒：倒在原地 DeathDelay 秒（播倒地動畫）再消失，地上留血漬
		if (DeathDelay > 0.f)
		{
			SetLifeSpan(DeathDelay);
		}
		else
		{
			Destroy();
		}
		return;
	}
	// 其他：走回門口再消失。坐著的客人先在原地站起來 StandUpDelay 秒（不會邊滑邊站）。
	const bool bWasSitting = bSeated && !bMoving;
	bOrderWhenArrived = false;
	bDestroyWhenArrived = true;
	MoveToLocation(ExitLocation, FRotator::ZeroRotator, /*bUseFinalRotation=*/false);
	if (bWasSitting && bMoving)
	{
		MoveHoldTime = StandUpDelay;
	}
}

#undef LOCTEXT_NAMESPACE
