// ian 的客人系統自動測試。
// 在 UE 裡：Tools → Session Frontend → Automation，搜尋「Restaurant.Ian」，勾起來按 Start Tests。
// 每個測試建一個空的測試世界（有 ARestaurantGameMode 管評分），直接生成客人／Spawner，用程式快轉時間，
// 檢查企劃規則：點餐、給對 +5、給錯 -25、咖啡要給齊、耐心、打倒、血漬沒清扣分、吃完座位空出來、凳子有番茄醬不能坐、排隊、打烊、服務滿 9 位過關、失敗、食材放置區。
// 不需要打開任何地圖；模型、動畫、手感還是要在 PIE／頭盔上看。

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EngineUtils.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Tests/AutomationCommon.h"
#include "Core/RestaurantGameMode.h"
#include "Core/RestaurantInteractable.h"
#include "Core/RestaurantPunchComponent.h"
#include "Interaction/BloodStain.h"
#include "Systems/Customer.h"
#include "Systems/CustomerSpawner.h"
#include "Systems/ItemStorageSlot.h"
#include "Systems/BloodStainPenaltyComponent.h"
#include "Systems/OrderSubsystem.h"
#include "Systems/RestaurantLevelSubsystem.h"

#define IAN_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace IanTests
{
	using E = ERestaurantItem;

	// 測試世界裡的客人沒有設定頭上氣泡的 Widget，會印一行警告；那不是錯誤，不要讓測試因此失敗。
	class FTestBase : public FAutomationTestBase
	{
	public:
		FTestBase(const FString& InName, const bool bInComplexTask) : FAutomationTestBase(InName, bInComplexTask) {}
		virtual bool SuppressLogWarnings() override { return true; }
	};

	// 測試用的遊戲世界：有 ARestaurantGameMode（評分從 100 開始），離開作用域時自動清掉
	struct FTestWorld
	{
		FTestWorldWrapper Wrapper;
		UWorld* World = nullptr;

		FTestWorld()
		{
			Wrapper.CreateTestWorld(EWorldType::Game);
			World = Wrapper.GetTestWorld();
			// 用 C++ 的 GameMode：不要載入專案預設的 BP_RestaurantGameMode（會生成玩家相關的東西）
			World->GetWorldSettings()->DefaultGameMode = ARestaurantGameMode::StaticClass();
			Wrapper.BeginPlayInTestWorld();
		}

		~FTestWorld()
		{
			Wrapper.DestroyTestWorld(/*bForceGarbageCollect=*/false);
		}

		URestaurantLevelSubsystem* Level() const { return World->GetSubsystem<URestaurantLevelSubsystem>(); }
		UOrderSubsystem* Orders() const { return World->GetSubsystem<UOrderSubsystem>(); }
		ARestaurantGameMode* GameMode() const { return ARestaurantGameMode::GetRestaurantGameMode(World); }
		int32 Rating() const { return GameMode() ? GameMode()->GetRating() : -1; }

		// 快轉 Seconds 秒（每 0.05 秒 Tick 一次：計時器、客人移動都會跑）
		void Advance(float Seconds)
		{
			const float Step = 0.05f;
			for (float Time = 0.f; Time < Seconds; Time += Step)
			{
				Wrapper.TickTestWorld(Step);
			}
		}

		ATargetPoint* Point(const FVector& Location) const
		{
			return World->SpawnActor<ATargetPoint>(Location, FRotator::ZeroRotator);
		}

		// 一個方塊（地板、凳子）：Scale 1 = 1 公尺。neil 的番茄醬會往下找這些表面
		void Box(const FVector& Center, const FVector& Scale) const
		{
			AStaticMeshActor* Shape = World->SpawnActor<AStaticMeshActor>(Center, FRotator::ZeroRotator);
			Shape->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Shape->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			Shape->SetActorScale3D(Scale);
		}

		// 直接生成一位已經入座的客人（不經過 Spawner），等到他點好餐
		ACustomer* SeatedCustomer()
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			ACustomer* Customer = World->SpawnActor<ACustomer>(ACustomer::StaticClass(), FTransform::Identity, Params);
			Customer->StartWaiting();
			Customer->StartOrder(0); // 1 號桌
			Advance(Customer->OrderDelay + 0.1f);
			return Customer;
		}

		// Spawner：Seats 個座位（座位點就在門口，客人一生成就到了），每 Interval 秒來一位客人
		ACustomerSpawner* Spawner(int32 Seats, float Interval, int32 MaxQueue, float FirstSpawnDelay = 0.f)
		{
			ACustomerSpawner* Spawner = World->SpawnActorDeferred<ACustomerSpawner>(ACustomerSpawner::StaticClass(), FTransform::Identity);
			Spawner->CustomerClass = ACustomer::StaticClass();
			Spawner->SpawnIntervalStart = Interval; // 固定間隔：不要越來越快，其他測試比較好算
			Spawner->SpawnIntervalEnd = Interval;
			Spawner->FirstSpawnDelay = FirstSpawnDelay; // 預設 0：馬上來第一位，其他測試比較好寫
			Spawner->MaxQueueLength = MaxQueue;
			for (int32 i = 0; i < Seats; ++i)
			{
				FCustomerSeat Seat;
				Seat.SeatPoint = Point(FVector::ZeroVector);
				Seat.TablePoint = Point(FVector(50.f, 0.f, 0.f));
				Spawner->Seats.Add(Seat);
			}
			Spawner->FinishSpawning(FTransform::Identity); // BeginPlay：開始一關，FirstSpawnDelay 秒後來第一位
			return Spawner;
		}
	};

	// 給客人他點的菜（和咖啡）
	void ServeFullOrder(ACustomer* Customer)
	{
		Customer->ReceiveItem(Customer->GetOrderedDish());
		if (Customer->WantsCoffee())
		{
			Customer->ReceiveItem(E::Coffee);
		}
	}

	// 跟客人點的不一樣的菜
	E OtherDish(E Dish)
	{
		return Dish == E::EggFriedRice ? E::Salad : E::EggFriedRice;
	}

	void Punch(ACustomer* Customer, int32 Times)
	{
		for (int32 i = 0; i < Times; ++i)
		{
			UGameplayStatics::ApplyDamage(Customer, 25.f, nullptr, nullptr, UDamageType::StaticClass());
		}
	}

// 下面的測試也放在 IanTests 裡，不要在檔案層級寫 using namespace（#21）：
// UE 的 unity build 會把好幾個 .cpp 併成一個檔案編譯，neil 的測試也有 FTestWorld，會撞名。

// ---------------------------------------------------------------- 客人

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestOrder, FTestBase, "Restaurant.Ian.Customer.OrderAfterDelay", IAN_TEST_FLAGS)
bool FIanTestOrder::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();

	ACustomer* Customer = W.World->SpawnActor<ACustomer>();
	Customer->StartWaiting();
	Customer->StartOrder(1); // 2 號桌
	W.Advance(Customer->OrderDelay - 0.5f);
	TestFalse(TEXT("入座後 OrderDelay 秒內還沒點餐"), Customer->HasOrdered());
	TestFalse(TEXT("還沒點餐不能收東西"), Customer->ReceiveItem(E::EggFriedRice));
	TestEqual(TEXT("還沒點餐給東西不扣分"), W.Rating(), 100);

	W.Advance(1.f);
	TestTrue(TEXT("過了 OrderDelay 秒點好餐"), Customer->HasOrdered());
	TestTrue(TEXT("點好餐在等餐"), Customer->IsWaitingForFood());
	TestEqual(TEXT("點餐單有 1 張"), W.Orders()->GetActiveOrders().Num(), 1);
	if (W.Orders()->GetActiveOrders().Num() == 1)
	{
		TestEqual(TEXT("點餐單是 2 號桌"), W.Orders()->GetActiveOrders()[0].TableNumber, 2);
	}
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestRandomBody, FTestBase, "Restaurant.Ian.Customer.RandomBody", IAN_TEST_FLAGS)
bool FIanTestRandomBody::RunTest(const FString& Parameters)
{
	// C++ 預設填好 rayyo 的男女模型（#50）
	const TArray<TObjectPtr<USkeletalMesh>>& Defaults = GetDefault<ACustomer>()->BodyMeshes;
	const auto HasMesh = [&Defaults](const TCHAR* Name)
	{
		return Defaults.ContainsByPredicate([Name](const TObjectPtr<USkeletalMesh>& Mesh) { return Mesh && Mesh->GetName() == Name; });
	};
	TestTrue(TEXT("預設有男生 SK_Customer"), HasMesh(TEXT("SK_Customer")));
	TestTrue(TEXT("預設有女生 SK_Customer_F"), HasMesh(TEXT("SK_Customer_F")));

	// 生成 40 個客人：每個都用清單裡的模型，而且男女都會出現
	FTestWorld W;
	TSet<USkeletalMesh*> Used;
	bool bAllFromList = true;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; // 40 個疊在同一點
	for (int32 Index = 0; Index < 40; ++Index)
	{
		ACustomer* Customer = W.World->SpawnActor<ACustomer>(ACustomer::StaticClass(), FTransform::Identity, Params);
		if (!TestNotNull(TEXT("客人生成成功"), Customer))
		{
			return false;
		}
		USkeletalMesh* Body = Customer->GetMesh()->GetSkeletalMeshAsset();
		bAllFromList &= Defaults.Contains(Body);
		Used.Add(Body);
	}
	TestTrue(TEXT("客人的模型都來自 BodyMeshes"), bAllFromList);
	TestEqual(TEXT("40 個客人男女都有"), Used.Num(), Defaults.Num());
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestServe, FTestBase, "Restaurant.Ian.Customer.ServeCorrect", IAN_TEST_FLAGS)
bool FIanTestServe::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();
	W.GameMode()->AddRating(-50); // 評分上限 100：先降到 50 才看得出 +5

	ACustomer* Customer = W.SeatedCustomer();
	ServeFullOrder(Customer);
	TestTrue(TEXT("餐點到齊開始吃"), Customer->IsEating());
	TestEqual(TEXT("給對 +5"), W.Rating(), 55);
	TestEqual(TEXT("服務完成 +1"), W.Level()->GetServedCount(), 1);
	TestEqual(TEXT("開始吃就拿掉點餐單"), W.Orders()->GetActiveOrders().Num(), 0);
	TestFalse(TEXT("吃飯時不收東西"), Customer->ReceiveItem(E::Salad));
	TestEqual(TEXT("吃飯時給東西不扣分"), W.Rating(), 55);

	W.Advance(Customer->EatDuration + Customer->StandUpDelay + 0.5f);
	TestFalse(TEXT("吃完離開（消失）"), IsValid(Customer));
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestWrongItem, FTestBase, "Restaurant.Ian.Customer.WrongItem", IAN_TEST_FLAGS)
bool FIanTestWrongItem::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();

	ACustomer* Customer = W.SeatedCustomer();
	TestFalse(TEXT("給錯回傳 false"), Customer->ReceiveItem(OtherDish(Customer->GetOrderedDish())));
	TestEqual(TEXT("給錯 -25"), W.Rating(), 75);
	TestEqual(TEXT("給錯 +1"), W.Level()->GetWrongItemCount(), 1);
	TestTrue(TEXT("給錯客人離開"), Customer->IsLeaving());
	TestEqual(TEXT("點餐單拿掉"), W.Orders()->GetActiveOrders().Num(), 0);
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestCoffee, FTestBase, "Restaurant.Ian.Customer.CoffeeNeedsBoth", IAN_TEST_FLAGS)
bool FIanTestCoffee::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();

	// 點餐是隨機的：一直換客人，直到有人點咖啡
	ACustomer* Customer = nullptr;
	for (int32 Try = 0; Try < 100 && !Customer; ++Try)
	{
		ACustomer* Candidate = W.SeatedCustomer();
		if (Candidate->WantsCoffee())
		{
			Customer = Candidate;
		}
		else
		{
			Candidate->Destroy();
		}
	}
	if (!TestNotNull(TEXT("100 位客人裡有人點咖啡"), Customer))
	{
		return false;
	}

	TestTrue(TEXT("只給菜：收下"), Customer->ReceiveItem(Customer->GetOrderedDish()));
	TestTrue(TEXT("菜送到了"), Customer->IsDishDelivered());
	TestFalse(TEXT("只給菜：還沒開始吃"), Customer->IsEating());
	TestFalse(TEXT("只給菜：不會離開"), Customer->IsLeaving());
	TestEqual(TEXT("只給菜：不加分也不扣分"), W.Rating(), 100);

	TestFalse(TEXT("同一道菜再給一次 = 給錯"), Customer->ReceiveItem(Customer->GetOrderedDish()));
	TestTrue(TEXT("給錯就離開"), Customer->IsLeaving());

	// 再來一位點咖啡的：先給咖啡再給菜
	ACustomer* Second = nullptr;
	for (int32 Try = 0; Try < 100 && !Second; ++Try)
	{
		ACustomer* Candidate = W.SeatedCustomer();
		if (Candidate->WantsCoffee())
		{
			Second = Candidate;
		}
		else
		{
			Candidate->Destroy();
		}
	}
	if (TestNotNull(TEXT("第二位點咖啡的客人"), Second))
	{
		Second->ReceiveItem(E::Coffee);
		TestTrue(TEXT("先給咖啡：咖啡送到了"), Second->IsCoffeeDelivered());
		TestFalse(TEXT("先給咖啡：還沒開始吃"), Second->IsEating());
		Second->ReceiveItem(Second->GetOrderedDish());
		TestTrue(TEXT("兩樣都給了才開始吃"), Second->IsEating());
	}
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestPatience, FTestBase, "Restaurant.Ian.Customer.Patience", IAN_TEST_FLAGS)
bool FIanTestPatience::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();

	ACustomer* Customer = W.SeatedCustomer();
	TestEqual(TEXT("點完餐是綠燈"), Customer->GetMood(), ECustomerMood::Green);

	W.Advance(Customer->GreenDuration + 0.2f);
	TestEqual(TEXT("綠燈時間到變黃燈"), Customer->GetMood(), ECustomerMood::Yellow);
	TestEqual(TEXT("黃燈不扣分"), W.Rating(), 100);

	W.Advance(Customer->YellowDuration + 0.2f);
	if (TestTrue(TEXT("紅燈後先站起來（還沒消失）"), IsValid(Customer)))
	{
		TestEqual(TEXT("黃燈時間到變紅燈"), Customer->GetMood(), ECustomerMood::Red);
		TestTrue(TEXT("紅燈離開"), Customer->IsLeaving());
	}
	TestEqual(TEXT("紅燈離開 -25"), W.Rating(), 75);
	TestEqual(TEXT("紅燈離開 +1"), W.Level()->GetRanOutCount(), 1);
	return true;
}

// #63 neil 丟食材砸客人：ScalePatience(0.5) 剩下的耐心砍一半；沒在倒數時耐心不變，但血照扣
IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestScalePatience, FTestBase, "Restaurant.Ian.Customer.ScalePatience", IAN_TEST_FLAGS)
bool FIanTestScalePatience::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();
	{
		ACustomer* Customer = W.SeatedCustomer();
		const float Full = Customer->GreenDuration + Customer->YellowDuration;
		TestEqual(TEXT("點完餐耐心是滿的"), Customer->GetRemainingPatience(), Full, 0.2f);

		Customer->ScalePatience(0.5f); // 55 → 27.5：還比黃燈 20 秒長 → 綠燈剩 7.5 秒
		TestEqual(TEXT("綠燈砍一半"), Customer->GetRemainingPatience(), Full * 0.5f, 0.2f);
		TestEqual(TEXT("剩下比黃燈長 → 還是綠燈"), Customer->GetMood(), ECustomerMood::Green);

		W.Advance(Full * 0.5f - Customer->YellowDuration + 0.2f);
		TestEqual(TEXT("綠燈提早變黃燈"), Customer->GetMood(), ECustomerMood::Yellow);

		const float YellowLeft = Customer->GetRemainingPatience();
		Customer->ScalePatience(0.5f);
		TestEqual(TEXT("黃燈砍一半"), Customer->GetRemainingPatience(), YellowLeft * 0.5f, 0.2f);
		TestEqual(TEXT("黃燈維持黃燈"), Customer->GetMood(), ECustomerMood::Yellow);

		W.Advance(YellowLeft * 0.5f + 0.2f);
		TestTrue(TEXT("時間到紅燈離開"), !IsValid(Customer) || Customer->IsLeaving());
		TestEqual(TEXT("紅燈離開 -25"), W.Rating(), 75);
	}
	{
		ACustomer* Customer = W.SeatedCustomer();
		Customer->ScalePatience(0.f);
		TestTrue(TEXT("耐心砍到 0 → 紅燈離開"), !IsValid(Customer) || Customer->IsLeaving());
		TestEqual(TEXT("跟耐心用完一樣 -25"), W.Rating(), 50);
	}
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACustomer* Customer = W.World->SpawnActor<ACustomer>(ACustomer::StaticClass(), FTransform::Identity, Params);
		Customer->StartWaiting();
		Customer->StartOrder(0); // 剛入座、還沒點餐：計時暫停
		const float Before = Customer->GetRemainingPatience();
		Customer->ScalePatience(0.5f);
		TestEqual(TEXT("還沒點餐：耐心不變"), Customer->GetRemainingPatience(), Before, 0.01f);

		W.Advance(Customer->OrderDelay + 0.1f);
		ServeFullOrder(Customer);
		TestTrue(TEXT("開始吃"), Customer->IsEating());
		const float Health = Customer->GetHealth();
		Customer->ScalePatience(0.5f);
		Punch(Customer, 1);
		TestTrue(TEXT("吃飯中：耐心不變，繼續吃"), Customer->IsEating() && !Customer->IsLeaving());
		TestEqual(TEXT("吃飯中：血照扣"), Customer->GetHealth(), Health - 25.f, 0.01f);
	}
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestRejects, FTestBase, "Restaurant.Ian.Customer.RejectsNonFood", IAN_TEST_FLAGS)
bool FIanTestRejects::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();

	ACustomer* Customer = W.SeatedCustomer();
	for (const E Item : { E::None, E::DirtyBowl, E::CleanBowl, E::CleaningTool })
	{
		TestFalse(FString::Printf(TEXT("光線不能把 %d 給客人"), static_cast<int32>(Item)),
			IRestaurantInteractable::Execute_CanInteract(Customer, nullptr, Item));
	}
	TestTrue(TEXT("點的菜可以給"), IRestaurantInteractable::Execute_CanInteract(Customer, nullptr, Customer->GetOrderedDish()));
	TestEqual(TEXT("沒給東西不扣分"), W.Rating(), 100);
	TestFalse(TEXT("客人還在"), Customer->IsLeaving());
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestKnockedOut, FTestBase, "Restaurant.Ian.Customer.KnockedOut", IAN_TEST_FLAGS)
bool FIanTestKnockedOut::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();

	ACustomer* Customer = W.SeatedCustomer();
	Punch(Customer, 3);
	TestEqual(TEXT("打 3 拳剩 25 血"), Customer->GetHealth(), 25.f);
	TestFalse(TEXT("打 3 拳還沒倒"), Customer->IsDead());

	Punch(Customer, 1);
	TestTrue(TEXT("打 4 拳倒下"), Customer->IsDead());
	TestEqual(TEXT("打倒不扣分"), W.Rating(), 100);
	TestEqual(TEXT("打倒 +1"), W.Level()->GetKilledCount(), 1);
	TestEqual(TEXT("點餐單拿掉"), W.Orders()->GetActiveOrders().Num(), 0);
	TestFalse(TEXT("倒下後不能凝視"), IRestaurantGazeTarget::Execute_CanGaze(Customer, nullptr));

	W.Advance(Customer->DeathDelay - 0.5f);
	TestTrue(TEXT("DeathDelay 之前還躺在地上"), IsValid(Customer));
	W.Advance(1.f);
	TestFalse(TEXT("DeathDelay 之後消失"), IsValid(Customer));
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestHeadHit, FTestBase, "Restaurant.Ian.Customer.HeadHit", IAN_TEST_FLAGS)
bool FIanTestHeadHit::RunTest(const FString& Parameters)
{
	// 12/15 實測：打頭沒反應。客人吃飯時頭往前傾（離中心線 33 cm），頭跑出膠囊（半徑 34 cm）外面
	FTestWorld W;
	W.Level()->StartLevel();
	ACustomer* Customer = W.SeatedCustomer();
	USphereComponent* Head = Customer->HeadHitBox;
	if (!TestNotNull(TEXT("有頭的碰撞球"), Head))
	{
		return false;
	}
	TestEqual(TEXT("掛在 head 骨頭上（跟著動作移動）"), Head->GetAttachSocketName(), FName(TEXT("head")));
	TestTrue(TEXT("拳頭（WorldDynamic）碰得到"),
		Head->GetCollisionResponseToChannel(ECC_WorldDynamic) == ECR_Overlap && Head->GetGenerateOverlapEvents());
	TestTrue(TEXT("不擋光線"), Head->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Ignore);
	TestTrue(TEXT("不擋玩家"), Head->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Ignore);

	// 測試沒有畫面：角色預設只有被畫出來時才更新骨頭，這裡強制更新（遊戲裡看得到客人時本來就會更新）
	USkeletalMeshComponent* Body = Customer->GetMesh();
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Body->RefreshBoneTransforms();
	W.Advance(0.05f);
	// rayyo 的 head 骨頭帶 100 倍縮放：球不能跟著放大
	TestTrue(FString::Printf(TEXT("球的半徑跟頭差不多（%.0f cm）"), Head->GetScaledSphereRadius()),
		Head->GetScaledSphereRadius() > 15.f && Head->GetScaledSphereRadius() < 25.f);
	const float HeadZ = Head->GetComponentLocation().Z - Customer->GetMesh()->GetComponentLocation().Z;
	TestTrue(FString::Printf(TEXT("球在頭的位置（離腳底 %.0f cm，頭骨頭 119、頭頂 161）"), HeadZ), HeadZ > 125.f && HeadZ < 155.f);

	// 模擬頭跑出膠囊：把膠囊關掉，只剩頭的球。用 alex 真的拳頭元件，從遠處快速揮到頭上
	Customer->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FVector HeadPos = Head->GetComponentLocation();
	AActor* Hand = W.World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
	URestaurantPunchComponent* Fist = NewObject<URestaurantPunchComponent>(Hand);
	Hand->SetRootComponent(Fist);
	Fist->SetWorldLocation(HeadPos + FVector(200.f, 0.f, 0.f));
	Fist->RegisterComponent();
	W.Advance(0.05f);                                         // 記住起點
	Fist->SetWorldLocation(HeadPos + FVector(100.f, 0.f, 0.f));
	W.Advance(0.05f);                                         // 手速 100 cm / 0.05 秒 = 20 m/s
	const float Before = Customer->GetHealth();
	Fist->SetWorldLocation(HeadPos);
	TestEqual(TEXT("拳頭打到頭：扣 25 血"), Customer->GetHealth(), Before - Fist->Damage);

	// 倒下後頭的球也關掉（跟膠囊一樣，打不到了）
	Punch(Customer, 3);
	TestTrue(TEXT("倒下"), Customer->IsDead());
	TestEqual(TEXT("倒下後頭的球沒有碰撞"), Head->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
	Hand->Destroy();
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestStandUp, FTestBase, "Restaurant.Ian.Customer.StandUpBeforeLeaving", IAN_TEST_FLAGS)
bool FIanTestStandUp::RunTest(const FString& Parameters)
{
	FTestWorld W;
	W.Level()->StartLevel();

	ACustomer* Customer = W.SeatedCustomer();
	const FVector Seat(500.f, 0.f, 0.f); // 座位離門口（生成的位置）5 公尺
	Customer->SetActorLocation(Seat);
	Customer->SendAway(/*bAngry=*/false);
	TestTrue(TEXT("離開時馬上算在移動（動畫播站起來）"), Customer->IsMoving());

	W.Advance(Customer->StandUpDelay * 0.5f);
	TestTrue(TEXT("站起來的時候位置不動"), Customer->GetActorLocation().Equals(Seat, 0.1f));

	W.Advance(Customer->StandUpDelay);
	TestFalse(TEXT("站好之後開始往門口走"), Customer->GetActorLocation().Equals(Seat, 0.1f));
	TestTrue(TEXT("Closed 離開不扣分"), W.Rating() == 100);

	// 排隊中的客人（沒坐下）離開時不用站起來
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACustomer* Queued = W.World->SpawnActor<ACustomer>(ACustomer::StaticClass(), FTransform::Identity, Params);
	Queued->StartWaiting();
	Queued->SetActorLocation(Seat);
	Queued->SendAway(false);
	W.Advance(0.2f);
	TestFalse(TEXT("排隊的客人馬上開始走"), Queued->GetActorLocation().Equals(Seat, 0.1f));
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestStainPenalty, FTestBase, "Restaurant.Ian.Customer.BloodStainPenalty", IAN_TEST_FLAGS)
bool FIanTestStainPenalty::RunTest(const FString& Parameters)
{
	// 企劃（#4、#31）：血漬 2 分鐘沒清 -5，每灘只扣一次；清掉就不扣
	FTestWorld W;
	W.Level()->StartLevel();

	ACustomer* First = W.SeatedCustomer();
	TestEqual(TEXT("預設 120 秒"), First->BloodStainPenaltyDelay, 120.f);
	TestEqual(TEXT("預設扣 5 分"), First->BloodStainPenalty, 5);
	First->BloodStainClass = ATargetPoint::StaticClass(); // 用 TargetPoint 代替 neil 的 BP_BloodStain
	First->BloodStainPenaltyDelay = 10.f;                 // 測試縮短成 10 秒
	Punch(First, 4);

	TArray<ATargetPoint*> Stains;
	for (TActorIterator<ATargetPoint> It(W.World); It; ++It)
	{
		Stains.Add(*It);
	}
	if (!TestEqual(TEXT("打倒留一灘血漬"), Stains.Num(), 1))
	{
		return false;
	}
	TestNotNull(TEXT("血漬上有扣分計時器"), Stains[0]->FindComponentByClass<UBloodStainPenaltyComponent>());

	W.Advance(9.f);
	TestEqual(TEXT("時間還沒到不扣分"), W.Rating(), 100);
	W.Advance(1.5f);
	TestEqual(TEXT("時間到沒清 -5"), W.Rating(), 95);
	TestEqual(TEXT("沒清的血漬 +1"), W.Level()->GetUncleanedStainCount(), 1);
	W.Advance(20.f);
	TestEqual(TEXT("每灘只扣一次"), W.Rating(), 95);

	// 第二灘：時間到之前清掉 → 不扣
	ACustomer* Second = W.SeatedCustomer();
	Second->BloodStainClass = ATargetPoint::StaticClass();
	Second->BloodStainPenaltyDelay = 10.f;
	Punch(Second, 4);
	for (TActorIterator<ATargetPoint> It(W.World); It; ++It)
	{
		if (!Stains.Contains(*It))
		{
			It->Destroy(); // 玩家用拖把清掉
		}
	}
	W.Advance(15.f);
	TestEqual(TEXT("清掉的血漬不扣分"), W.Rating(), 95);
	TestEqual(TEXT("沒清的血漬還是 1"), W.Level()->GetUncleanedStainCount(), 1);
	return true;
}

// ---------------------------------------------------------------- Spawner：排隊、座位

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestQueue, FTestBase, "Restaurant.Ian.Spawner.SeatsAndQueue", IAN_TEST_FLAGS)
bool FIanTestQueue::RunTest(const FString& Parameters)
{
	FTestWorld W;
	ACustomerSpawner* Spawner = W.Spawner(/*Seats=*/1, /*Interval=*/1.f, /*MaxQueue=*/2);
	TestTrue(TEXT("放了 Spawner 就開始一關"), W.Level()->IsPlaying());
	TestTrue(TEXT("第一位客人馬上入座"), IsValid(Spawner->Seats[0].Occupant));
	TestEqual(TEXT("一開始沒人排隊"), Spawner->GetQueueLength(), 0);

	W.Advance(2.1f);
	TestEqual(TEXT("座位滿了：後來的 2 位去排隊"), Spawner->GetQueueLength(), 2);

	W.Advance(2.f);
	TestEqual(TEXT("排隊滿了：不會再多"), Spawner->GetQueueLength(), 2);
	TestEqual(TEXT("排隊滿了客人不來，不扣分"), W.Rating(), 100);
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestSpawnRamp, FTestBase, "Restaurant.Ian.Spawner.SpawnRamp", IAN_TEST_FLAGS)
bool FIanTestSpawnRamp::RunTest(const FString& Parameters)
{
	// 企劃（achen 12/11，#31）：一局 5 分鐘；開場每 20 秒 1 位，前 4 分鐘逐漸縮短，最後 1 分鐘每 8 秒 1 位
	FTestWorld W;
	TestEqual(TEXT("一局 300 秒"), W.Level()->LevelDuration, 300.f);

	int32 Spawned = 0;
	W.World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateLambda([&Spawned](AActor* Actor)
	{
		Spawned += Actor->IsA<ACustomer>() ? 1 : 0;
	}));

	ACustomerSpawner* Spawner = W.World->SpawnActorDeferred<ACustomerSpawner>(ACustomerSpawner::StaticClass(), FTransform::Identity);
	Spawner->CustomerClass = ACustomer::StaticClass();
	Spawner->FirstSpawnDelay = 0.f;
	Spawner->MaxQueueLength = 100; // 沒有座位：全部排隊，只算來了幾位
	TestEqual(TEXT("開場 20 秒"), Spawner->GetSpawnIntervalAt(0.f), 20.f);
	TestEqual(TEXT("2 分鐘：一半 14 秒"), Spawner->GetSpawnIntervalAt(120.f), 14.f);
	TestEqual(TEXT("4 分鐘：8 秒"), Spawner->GetSpawnIntervalAt(240.f), 8.f);
	TestEqual(TEXT("最後 1 分鐘維持 8 秒"), Spawner->GetSpawnIntervalAt(290.f), 8.f);
	Spawner->FinishSpawning(FTransform::Identity);

	W.Advance(0.1f);
	TestEqual(TEXT("開始就來第 1 位"), Spawned, 1);
	W.Advance(19.7f);
	TestEqual(TEXT("19.8 秒：還沒來第 2 位"), Spawned, 1);
	W.Advance(0.4f);
	TestEqual(TEXT("20 秒：第 2 位"), Spawned, 2);
	W.Advance(18.6f);
	TestEqual(TEXT("38.8 秒：還沒來第 3 位"), Spawned, 2);
	W.Advance(0.4f);
	TestEqual(TEXT("39 秒：第 3 位（間隔縮短成 19 秒）"), Spawned, 3);
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestFirstDelay, FTestBase, "Restaurant.Ian.Spawner.FirstCustomerDelay", IAN_TEST_FLAGS)
bool FIanTestFirstDelay::RunTest(const FString& Parameters)
{
	// 開始選單會在第一幀暫停遊戲：第一位客人要晚一點才生成，門口才不會先站一個人
	FTestWorld W;
	ACustomerSpawner* Spawner = W.Spawner(/*Seats=*/1, /*Interval=*/30.f, /*MaxQueue=*/5, /*FirstSpawnDelay=*/1.f);
	TestFalse(TEXT("開始當下還沒有客人"), IsValid(Spawner->Seats[0].Occupant));
	W.Advance(0.5f);
	TestFalse(TEXT("0.5 秒：還沒有客人"), IsValid(Spawner->Seats[0].Occupant));
	W.Advance(0.6f);
	TestTrue(TEXT("1 秒後第一位客人來了"), IsValid(Spawner->Seats[0].Occupant));
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestSeatFreed, FTestBase, "Restaurant.Ian.Spawner.SeatFreedAfterEating", IAN_TEST_FLAGS)
bool FIanTestSeatFreed::RunTest(const FString& Parameters)
{
	// 企劃（#31）：刪掉碗的系統，客人吃完不留髒碗，排隊的人馬上入座
	FTestWorld W;
	ACustomerSpawner* Spawner = W.Spawner(/*Seats=*/1, /*Interval=*/1.f, /*MaxQueue=*/5);
	ACustomer* First = Spawner->Seats[0].Occupant;
	if (!TestNotNull(TEXT("第一位客人入座"), First))
	{
		return false;
	}
	W.Advance(First->OrderDelay + 0.1f);
	TestTrue(TEXT("桌上有上菜點"), IsValid(Spawner->Seats[0].ServingSpot));
	TestTrue(TEXT("排隊的人在等"), Spawner->GetQueueLength() > 0);
	ServeFullOrder(First);
	W.Advance(First->EatDuration + 0.2f);

	ACustomer* Next = Spawner->Seats[0].Occupant;
	TestTrue(TEXT("吃完：排隊的人馬上入座"), IsValid(Next) && Next != First);
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestStainedSeat, FTestBase, "Restaurant.Ian.Spawner.StainedSeatWaitsForCleaning", IAN_TEST_FLAGS)
bool FIanTestStainedSeat::RunTest(const FString& Parameters)
{
	// neil（#44）：客人坐著被打倒，凳子上有番茄醬 → 清乾淨之前這個座位不安排客人，清完排隊的人馬上入座。
	// 番茄醬清乾淨的那一刻就停止「5 分鐘沒清扣分」的倒數（清潔特效還在播也不會被扣）。
	UClass* StainClass = LoadClass<ABloodStain>(nullptr, TEXT("/Game/Interaction/BP_BloodStain.BP_BloodStain_C"));
	if (!TestNotNull(TEXT("neil 的 BP_BloodStain 載入"), StainClass))
	{
		return false;
	}

	FTestWorld W;
	ACustomerSpawner* Spawner = W.Spawner(/*Seats=*/1, /*Interval=*/1.f, /*MaxQueue=*/5);
	ACustomer* First = Spawner->Seats[0].Occupant;
	if (!TestNotNull(TEXT("第一位客人入座"), First))
	{
		return false;
	}
	// 座位點（客人身體中心）在原點：膠囊底部下面 10 cm 是凳面，再下面 60 cm 是地板
	const float Bottom = -First->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	W.Box(FVector(0.f, 0.f, Bottom - 80.f), FVector(10.f, 10.f, 0.2f)); // 地板，頂面 Bottom - 70
	W.Box(FVector(0.f, 0.f, Bottom - 40.f), FVector(0.4f, 0.4f, 0.6f)); // 凳子，頂面 Bottom - 10
	First->BloodStainClass = StainClass;

	W.Advance(1.1f);
	TestTrue(TEXT("有人在排隊"), Spawner->GetQueueLength() > 0);

	Punch(First, 4);
	ABloodStain* Stain = Cast<ABloodStain>(First->GetBloodStain());
	if (!TestNotNull(TEXT("打倒留下番茄醬"), Stain))
	{
		return false;
	}
	TestTrue(TEXT("番茄醬噴到凳子上"), Stain->IsOnSeat());
	TestFalse(TEXT("凳子髒了：座位不安排客人"), IsValid(Spawner->Seats[0].Occupant));
	UBloodStainPenaltyComponent* Penalty = Stain->FindComponentByClass<UBloodStainPenaltyComponent>();
	TestTrue(TEXT("扣分倒數在跑"), Penalty && Penalty->GetRemainingTime() > 0.f);

	W.Advance(3.f);
	TestFalse(TEXT("沒清之前：排隊的人不入座"), IsValid(Spawner->Seats[0].Occupant));
	TestTrue(TEXT("排隊的人還在等"), Spawner->GetQueueLength() > 0);

	IRestaurantInteractable::Execute_Interact(Stain, nullptr, E::CleaningTool); // 玩家拿拖把清
	W.Advance(Stain->MopInTime + Stain->MopStrokeTime + 0.1f);
	ACustomer* Next = Spawner->Seats[0].Occupant;
	TestTrue(TEXT("清乾淨：排隊的人馬上入座"), IsValid(Next) && Next != First);
	if (IsValid(Stain) && IsValid(Penalty))
	{
		TestEqual(TEXT("清乾淨（特效還在播）：扣分倒數停止"), Penalty->GetRemainingTime(), 0.f);
	}
	TestEqual(TEXT("清乾淨不扣分"), W.Level()->GetUncleanedStainCount(), 0);
	return true;
}

// ---------------------------------------------------------------- 關卡結束

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestEarlyClear, FTestBase, "Restaurant.Ian.Level.ClearAfterNineServed", IAN_TEST_FLAGS)
bool FIanTestEarlyClear::RunTest(const FString& Parameters)
{
	// 企劃（#36）：服務完成第 9 位客人的那一刻直接過關，不用等 10 分鐘；場上剩下的客人開心離開
	FTestWorld W;
	ACustomerSpawner* Spawner = W.Spawner(/*Seats=*/1, /*Interval=*/1.f, /*MaxQueue=*/5);
	TestEqual(TEXT("預設 9 位"), W.Level()->ClearServedCount, 9);
	W.Advance(2.1f);
	TestTrue(TEXT("有人排隊"), Spawner->GetQueueLength() > 0);

	for (int32 i = 0; i < 8; ++i)
	{
		ServeFullOrder(W.SeatedCustomer());
	}
	TestEqual(TEXT("服務 8 位"), W.Level()->GetServedCount(), 8);
	TestTrue(TEXT("8 位還在營業"), W.Level()->IsPlaying());

	ServeFullOrder(W.SeatedCustomer());
	TestEqual(TEXT("第 9 位：過關"), W.Level()->GetLevelState(), ERestaurantLevelState::Cleared);
	TestTrue(TEXT("是服務滿 9 位過關"), W.Level()->WasClearedByServedCount());
	TestEqual(TEXT("排隊的人離開"), Spawner->GetQueueLength(), 0);
	if (ACustomer* Seated = Spawner->Seats[0].Occupant)
	{
		TestTrue(TEXT("座位上的人離開、沒生氣"), Seated->IsLeaving() && Seated->GetMood() != ECustomerMood::Red);
	}
	TestEqual(TEXT("過關不扣分"), W.Rating(), 100);

	W.Advance(3.f);
	TestEqual(TEXT("過關後不再來客人"), Spawner->GetQueueLength(), 0);
	return true;
}


IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestClosing, FTestBase, "Restaurant.Ian.Level.ClosingThenCleared", IAN_TEST_FLAGS)
bool FIanTestClosing::RunTest(const FString& Parameters)
{
	FTestWorld W;
	ACustomerSpawner* Spawner = W.Spawner(/*Seats=*/1, /*Interval=*/1.f, /*MaxQueue=*/5);
	W.Advance(2.1f);
	ACustomer* Seated = Spawner->Seats[0].Occupant;
	TestTrue(TEXT("有人排隊"), Spawner->GetQueueLength() > 0);

	W.Level()->SetRemainingTime(0.5f);
	W.Advance(0.6f);
	TestTrue(TEXT("時間到：打烊"), W.Level()->IsClosing());
	TestEqual(TEXT("打烊：排隊的人離開"), Spawner->GetQueueLength(), 0);
	TestEqual(TEXT("排隊的人離開不扣分"), W.Rating(), 100);
	TestTrue(TEXT("座位上的客人還在"), IsValid(Seated) && !Seated->IsLeaving());

	W.Advance(5.f);
	TestFalse(TEXT("打烊後不再來客人"), Spawner->GetQueueLength() > 0);

	if (IsValid(Seated))
	{
		W.GameMode()->AddRating(-50);
		ServeFullOrder(Seated);
		TestEqual(TEXT("打烊中服務照樣 +5"), W.Rating(), 55);
		TestTrue(TEXT("吃完之前還在打烊"), W.Level()->IsClosing());
		W.Advance(Seated->EatDuration + 0.5f); // 吃完一離開（OnLeft）座位就空了，不用等走到門口
	}
	TestEqual(TEXT("最後一位客人走了：過關"), W.Level()->GetLevelState(), ERestaurantLevelState::Cleared);
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestFail, FTestBase, "Restaurant.Ian.Level.FailAtZero", IAN_TEST_FLAGS)
bool FIanTestFail::RunTest(const FString& Parameters)
{
	FTestWorld W;
	ACustomerSpawner* Spawner = W.Spawner(/*Seats=*/1, /*Interval=*/1.f, /*MaxQueue=*/5);
	W.Advance(2.1f);
	ACustomer* Seated = Spawner->Seats[0].Occupant;
	if (!TestNotNull(TEXT("有人入座"), Seated))
	{
		return false;
	}
	W.Advance(Seated->OrderDelay); // 等他點好餐（還沒點餐給東西不算給錯）
	TestTrue(TEXT("入座的客人點好餐"), Seated->HasOrdered());
	TArray<ACustomer*> Waiting;
	for (TActorIterator<ACustomer> It(W.World); It; ++It)
	{
		if (*It != Seated)
		{
			Waiting.Add(*It);
		}
	}

	W.GameMode()->AddRating(-75); // 剩 25：再給錯一次就 0 分
	Seated->ReceiveItem(OtherDish(Seated->GetOrderedDish()));
	TestEqual(TEXT("扣到 0 分"), W.Rating(), 0);
	TestEqual(TEXT("扣到 0：失敗"), W.Level()->GetLevelState(), ERestaurantLevelState::Failed);
	TestEqual(TEXT("結算統計記到最後一次給錯"), W.Level()->GetWrongItemCount(), 1);
	for (ACustomer* Customer : Waiting)
	{
		if (IsValid(Customer))
		{
			TestTrue(TEXT("排隊的人生氣離開"), Customer->IsLeaving() && Customer->GetMood() == ECustomerMood::Red);
		}
	}

	W.Advance(3.f);
	TestEqual(TEXT("失敗後不再來客人"), Spawner->GetQueueLength(), 0);
	return true;
}

// ---------------------------------------------------------------- 食材放置區

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestStorageSlot, FTestBase, "Restaurant.Ian.StorageSlot.PutAndTake", IAN_TEST_FLAGS)
bool FIanTestStorageSlot::RunTest(const FString& Parameters)
{
	// PLAN：食材放置區 8 格，放置／拿取，暫放物品。一格只放 1 個
	FTestWorld W;
	AItemStorageSlot* Slot = W.World->SpawnActor<AItemStorageSlot>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("放置格生成"), Slot))
	{
		return false;
	}
	TestTrue(TEXT("一開始是空的"), Slot->IsEmpty());
	TestFalse(TEXT("空手對空格子：不能互動"), IRestaurantInteractable::Execute_CanInteract(Slot, nullptr, E::None));
	TestTrue(TEXT("光線點得到"), Slot->HitBox->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block);

	TestTrue(TEXT("拿著蛋：可以放"), IRestaurantInteractable::Execute_CanInteract(Slot, nullptr, E::Egg));
	TestEqual(TEXT("放上去：手上空了"), IRestaurantInteractable::Execute_Interact(Slot, nullptr, E::Egg), E::None);
	TestEqual(TEXT("格子上是蛋"), Slot->GetStoredItem(), E::Egg);
	TestTrue(TEXT("看得到蛋的模型"), Slot->ItemDisplay->IsVisible() && Slot->ItemDisplay->GetStaticMesh() != nullptr);

	TestFalse(TEXT("格子滿了又拿著咖啡：不能放"), IRestaurantInteractable::Execute_CanInteract(Slot, nullptr, E::Coffee));
	TestEqual(TEXT("硬放：咖啡還在手上"), IRestaurantInteractable::Execute_Interact(Slot, nullptr, E::Coffee), E::Coffee);
	TestEqual(TEXT("格子上還是蛋"), Slot->GetStoredItem(), E::Egg);

	TestTrue(TEXT("空手：可以拿"), IRestaurantInteractable::Execute_CanInteract(Slot, nullptr, E::None));
	TestEqual(TEXT("拿走：手上是蛋"), IRestaurantInteractable::Execute_Interact(Slot, nullptr, E::None), E::Egg);
	TestTrue(TEXT("格子空了"), Slot->IsEmpty());
	TestFalse(TEXT("模型藏起來"), Slot->ItemDisplay->IsVisible());

	// 做好的菜、拖把也能放；太大的東西縮進格子裡
	Slot->SetStoredItem(E::CleaningTool);
	const FBoxSphereBounds Bounds = Slot->ItemDisplay->Bounds;
	TestTrue(TEXT("拖把縮到 ItemMaxSize 以內"), Bounds.BoxExtent.GetMax() * 2.f <= Slot->ItemMaxSize + 0.5f);

	// rayyo 的 SM_Tray（#46，30x30x2.6 cm，軸心在底部中心）自動套用：托盤底部貼檯面，東西放在托盤上面
	const FBoxSphereBounds TrayBounds = Slot->Tray->Bounds;
	if (TestNotNull(TEXT("托盤 SM_Tray 自動套用"), Slot->Tray->GetStaticMesh().Get()))
	{
		TestTrue(TEXT("托盤底部貼檯面"), FMath::Abs(TrayBounds.Origin.Z - TrayBounds.BoxExtent.Z) < 0.5f);
		TestTrue(TEXT("托盤放在格子中間"), FVector2D(TrayBounds.Origin).Size() < 0.5f);
		TestTrue(TEXT("模型底部放在托盤上"),
			FMath::Abs(Bounds.Origin.Z - Bounds.BoxExtent.Z - (TrayBounds.Origin.Z + TrayBounds.BoxExtent.Z)) < 0.5f);
	}

	// 換成別的托盤也照樣放在上面。這裡用 2 cm 厚的方塊代替
	Slot->Tray->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Slot->Tray->SetRelativeScale3D(FVector(0.3f, 0.3f, 0.02f)); // 中心在原點：頂面 1 cm
	Slot->Tray->SetRelativeLocation(FVector(0.f, 0.f, 1.f));    // 底部貼檯面：頂面 2 cm
	Slot->SetStoredItem(E::Egg);
	const FBoxSphereBounds OnTray = Slot->ItemDisplay->Bounds;
	TestTrue(TEXT("有托盤：東西放在托盤上"), FMath::Abs(OnTray.Origin.Z - OnTray.BoxExtent.Z - 2.f) < 0.5f);
	return true;
}

IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(FIanTestStorageSlotBowl, FTestBase, "Restaurant.Ian.StorageSlot.DishInBowl", IAN_TEST_FLAGS)
bool FIanTestStorageSlotBowl::RunTest(const FString& Parameters)
{
	// 12/15 實測：放置格上做好的菜沒有碗。菜的模型不含碗，要跟上菜點、手上拿的一樣加 SM_CleanBowl
	FTestWorld W;
	AItemStorageSlot* Slot = W.World->SpawnActor<AItemStorageSlot>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("放置格生成"), Slot))
	{
		return false;
	}

	Slot->SetStoredItem(E::EggFriedRice);
	TestTrue(TEXT("蛋炒飯：看得到菜"), Slot->ItemDisplay->IsVisible() && Slot->ItemDisplay->GetStaticMesh() != nullptr);
	const UStaticMesh* Bowl = Slot->BowlDisplay->GetStaticMesh();
	if (TestNotNull(TEXT("蛋炒飯：下面有碗"), Bowl))
	{
		TestEqual(TEXT("碗是 SM_CleanBowl"), Bowl->GetName(), FString(TEXT("SM_CleanBowl")));
		TestTrue(TEXT("碗看得到"), Slot->BowlDisplay->IsVisible());

		// 菜＋碗合起來縮進格子，底部放在托盤上
		const FBox Both = Slot->ItemDisplay->Bounds.GetBox() + Slot->BowlDisplay->Bounds.GetBox();
		TestTrue(TEXT("菜＋碗縮到 ItemMaxSize 以內"), Both.GetSize().GetMax() <= Slot->ItemMaxSize + 0.5f);
		const float TrayTop = Slot->Tray->GetStaticMesh() ? Slot->Tray->Bounds.Origin.Z + Slot->Tray->Bounds.BoxExtent.Z : 0.f;
		TestTrue(TEXT("菜＋碗底部放在托盤上"), FMath::Abs(Both.Min.Z - TrayTop) < 0.5f);
		TestTrue(TEXT("菜＋碗在格子中間"), FVector2D(Both.GetCenter()).Size() < 0.5f);
	}

	// 其他菜也一樣；食材、咖啡、拖把不加碗
	for (const E Dish : { E::BeefBrisketRice, E::SauceStirFryMeat, E::Salad })
	{
		Slot->SetStoredItem(E::None);
		Slot->SetStoredItem(Dish);
		TestTrue(FString::Printf(TEXT("菜 %d：有碗"), static_cast<int32>(Dish)), Slot->BowlDisplay->IsVisible());
	}
	for (const E NotDish : { E::Egg, E::Coffee, E::CleaningTool })
	{
		Slot->SetStoredItem(E::None);
		Slot->SetStoredItem(NotDish);
		TestFalse(FString::Printf(TEXT("不是菜 %d：沒有碗"), static_cast<int32>(NotDish)), Slot->BowlDisplay->IsVisible());
	}

	Slot->SetStoredItem(E::None);
	TestFalse(TEXT("拿走：碗也藏起來"), Slot->BowlDisplay->IsVisible());
	return true;
}

} // namespace IanTests

#endif // WITH_DEV_AUTOMATION_TESTS
