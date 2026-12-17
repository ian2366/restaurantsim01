// 客人（ian）：到店後開始綠→黃→紅計時（排隊時也在算）、入座點餐、收餐判定、血量。
// 流程：到店（排隊的耐心）→ 入座，等 OrderDelay 秒 → 點餐（換成等餐的耐心，重新從綠燈開始）
//       → 收到餐（+5）→ 吃 EatDuration 秒 → 離開
//
// 使用方式：建立藍圖子類別 BP_Customer（設定模型、動畫、BloodStainClass），交給 ACustomerSpawner 生成。
// 頭上的點餐氣泡（OrderBubble 元件）是 C++ 建立的：在 BP_Customer 選 OrderBubble，Widget Class 選 WBP_OrderBubble。
//
// 玩家怎麼給客人東西（已經接好 alex 的互動系統，不用另外寫）：
//   客人實作了 IRestaurantInteractable。玩家右手光線指著客人、按扳機（鍵盤 E），
//   物品欄「目前選的那一格」就會交給客人：收下 → 那格變空；給錯 → 扣分、客人離開，東西留在手上。
//   光線要指得到客人：C++ 已經把膠囊碰撞設成擋 Visibility，BP_Customer 不要把膠囊的 Collision Preset 改掉。
//
// 凝視展開點單（#9，PLAN 5.4、6.2）：客人實作 alex 的 IRestaurantGazeTarget。
//   入座點好餐、還沒開始吃的客人，玩家盯著看約 1 秒 → OnOrderExpanded(true)；視線移開、開始吃、離開 → OnOrderExpanded(false)。
//   kuoyc 的 UI 綁 OnOrderExpanded，展開時讀 GetOrderText / WantsCoffee / IsDishDelivered / IsCoffeeDelivered /
//   GetRemainingPatience / GetPatienceRatio 顯示完整點單。
//
// 物品一律用 alex 的 ERestaurantItem（Core/RestaurantTypes.h），中文名稱用 UItemNameLibrary。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Core/RestaurantTypes.h"
#include "Core/RestaurantInteractable.h"
#include "Core/RestaurantGazeTarget.h"
#include "Customer.generated.h"

class ACustomer;
class UMaterialInterface;
class USkeletalMesh;
class USphereComponent;
class UWidgetComponent;

UENUM(BlueprintType)
enum class ECustomerMood : uint8
{
	Green  UMETA(DisplayName = "Green"),  // 剛到店／剛點完餐
	Yellow UMETA(DisplayName = "Yellow"), // 開始不耐煩
	Red    UMETA(DisplayName = "Red"),    // 離開
};

UENUM(BlueprintType)
enum class ECustomerLeaveReason : uint8
{
	Served           UMETA(DisplayName = "Served"),           // 餐點都收到了
	RanOutOfPatience UMETA(DisplayName = "RanOutOfPatience"), // 紅燈離開（排隊中或坐著都有可能）
	WrongItem        UMETA(DisplayName = "WrongItem"),        // 給錯食物後離開
	Killed           UMETA(DisplayName = "Killed"),           // 被打死
	Closed           UMETA(DisplayName = "Closed"),           // 打烊（排隊的）或失敗（所有人生氣）被請走：不扣分、不算統計
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCustomerOrdered, ACustomer*, Customer, ERestaurantItem, Dish, bool, bWantsCoffee);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCustomerMoodChanged, ACustomer*, Customer, ECustomerMood, NewMood);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnCustomerHealthChanged, ACustomer*, Customer, float, Health, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCustomerItemReceived, ACustomer*, Customer, ERestaurantItem, Item);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCustomerLeft, ACustomer*, Customer, ECustomerLeaveReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCustomerOrderExpanded, ACustomer*, Customer, bool, bExpanded);

UCLASS()
class RESTAURANTSIM01_API ACustomer : public ACharacter, public IRestaurantInteractable, public IRestaurantGazeTarget
{
	GENERATED_BODY()

public:
	ACustomer();

	virtual void Tick(float DeltaSeconds) override;

	// 由 Spawner 呼叫：客人一到店（不管是去排隊還是直接入座）就開始綠→黃→紅計時。
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Customer")
	void StartWaiting();

	// 由 Spawner 呼叫：入座。排隊的計時停掉，等 OrderDelay 秒後從 4 道菜隨機點一道（和隨機要不要咖啡）。
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Customer")
	void StartOrder(int32 InSeatIndex);

	// 把一個東西交給客人。回傳 true 表示是客人要的。
	// 一般不用直接叫：玩家用光線互動時會經過 Interact 自動呼叫。測試指令 restaurant.Serve 也是叫這個。
	// 規則：點咖啡的客人要菜和咖啡都收到才算完成；只給一樣就繼續等，不算給錯。
	// 給了不要的東西 → 扣分，客人離開（bLeaveOnWrongItem）。還在排隊／還沒點餐的客人不收東西。
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Customer")
	bool ReceiveItem(ERestaurantItem Item);

	// 由 Spawner 呼叫：請客人離開（走回門口），離開原因是 Closed，不扣分、不算統計。
	//   時間到打烊：排隊的客人 SendAway(false)
	//   評分扣到 0 失敗：所有客人 SendAway(true)，先變紅燈（生氣）再離開
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Customer")
	void SendAway(bool bAngry);

	// 入座、點好餐、還在等餐（可以收東西、可以凝視點單）
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsWaitingForFood() const;

	// 被攻擊：alex 的揮拳元件會 ApplyDamage（一拳 25），這裡扣血，扣到 0 就死。
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// 移動到某個位置（排隊往前、入座）。預設用 WalkSpeed 滑過去（不會被東西擋住），到了再轉向 Spot 的方向。
	// 動畫藍圖（ABP_Customer）讀 IsMoving() 決定要不要播走路。
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Restaurant|Customer")
	void MoveToSpot(AActor* Spot);

	// ---- IRestaurantInteractable（alex 的互動介面）----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

	// ---- IRestaurantGazeTarget（alex 的凝視介面）：凝視約 1 秒展開完整點單 ----
	virtual bool CanGaze_Implementation(APawn* Viewer) const override;
	virtual FText GetGazeText_Implementation(APawn* Viewer) const override;
	virtual void OnGazeEnd_Implementation(APawn* Viewer) override;
	virtual void OnGazeTriggered_Implementation(APawn* Viewer) override;

	// 完整點單現在是不是展開的
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsOrderExpanded() const { return bOrderExpanded; }

	// ---- 狀態查詢（UI 用）----
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	ECustomerMood GetMood() const { return Mood; }

	// 剩下的耐心（秒）：再過幾秒變紅燈離開（綠燈時 = 綠燈剩下的秒數 + 整段黃燈）。
	// 計時暫停時（剛入座還沒點餐、正在吃）回傳滿的耐心；正在離開回傳 0。
	// kuoyc：凝視客人展開完整點單時顯示這個。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	float GetRemainingPatience() const;

	// 剩下的耐心比例：1 = 滿，0 = 變紅燈離開。耐心條用這個。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	float GetPatienceRatio() const;

	// 目前燈號（綠或黃）還剩幾秒
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	float GetMoodTimeRemaining() const;

	// 剩下的耐心 × Factor（0.5 = 砍一半），燈號照新的剩餘時間重算：剩下的比黃燈長 → 綠燈，否則黃燈，0 → 紅燈離開。
	// 只有正在倒數時有效（排隊、等餐）；剛入座還沒點餐、正在吃、正在離開時不變。
	// neil：食材砸中客人時用名字找這個函式呼叫（#63），名字和參數不要改。
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Customer")
	void ScalePatience(float Factor);

	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	ERestaurantItem GetOrderedDish() const { return OrderedDish; }

	// 菜的中文名稱，頭上氣泡、點餐單用
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	FText GetOrderedDishName() const { return OrderedDishName; }

	// 點餐了沒（還沒點的話氣泡先不要顯示）
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool HasOrdered() const { return OrderedDish != ERestaurantItem::None; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool WantsCoffee() const { return bWantsCoffee; }

	// 點單文字，例如「蛋炒飯 + 咖啡」（沒點咖啡就只有菜名）。還沒點餐是空的。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	FText GetOrderText() const;

	// 菜送到了沒（點咖啡的客人可能先收到一樣）
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsDishDelivered() const { return HasOrdered() && bDishDelivered; }

	// 咖啡送到了沒（沒點咖啡的客人回傳 false）
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsCoffeeDelivered() const { return bWantsCoffee && bCoffeeDelivered; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	int32 GetSeatIndex() const { return SeatIndex; }

	// 幾號桌（從 1 開始，點餐單用）。還在排隊回傳 0。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	int32 GetTableNumber() const { return SeatIndex == INDEX_NONE ? 0 : SeatIndex + 1; }

	// false 代表還在排隊
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsSeated() const { return bSeated; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsLeaving() const { return bLeaving; }

	// 正在走（滑）向某個位置：動畫藍圖用來播走路
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsMoving() const { return bMoving; }

	// 餐點都收到了，正在吃（吃完才離開）
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsEating() const { return bEating; }

	// 被打倒了（動畫藍圖用來播倒地）。倒下後過 DeathDelay 秒才消失。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	bool IsDead() const { return bDead; }

	// 被打倒時生成的血漬（沒被打倒、或血漬已經清掉 Destroy 了是 nullptr）。
	// Spawner 用它知道凳子上的番茄醬什麼時候清乾淨，清完才讓排隊的人入座（#44）。
	UFUNCTION(BlueprintPure, Category = "Restaurant|Customer")
	AActor* GetBloodStain() const { return BloodStain; }

	// ---- 事件（UI、Spawner 綁定）----
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Customer")
	FOnCustomerOrdered OnOrdered;

	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Customer")
	FOnCustomerMoodChanged OnMoodChanged;

	// 第一次受傷時 UI 才顯示血條
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Customer")
	FOnCustomerHealthChanged OnHealthChanged;

	// 收下一樣對的東西（菜或咖啡）。上菜點用它把菜擺到桌上。
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Customer")
	FOnCustomerItemReceived OnItemReceived;

	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Customer")
	FOnCustomerLeft OnLeft;

	// 完整點單展開（true）／收起（false）。kuoyc 的點單 UI 綁這個。
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|Customer")
	FOnCustomerOrderExpanded OnOrderExpanded;

	// 頭上的點餐氣泡。點餐後顯示菜名，並一直轉向玩家（VR 玩家走到哪都看得到）。
	// 位置、大小可以在 BP_Customer 裡調整；Widget Class 選 WBP_OrderBubble。
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	TObjectPtr<UWidgetComponent> OrderBubble;

	// 頭的碰撞球：rayyo 的客人頭很大（頭骨頭 119 cm、頭頂 161 cm），吃飯時頭往前傾，會跑出膠囊（半徑 34 cm）外面，
	// 打頭沒反應（12/15 實測）。掛在 head 骨頭上跟著動作移動；alex 的拳頭（RestaurantPunchComponent）碰到它也算打到客人。
	// 只跟拳頭（WorldDynamic）重疊，不擋光線、不擋玩家
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	TObjectPtr<USphereComponent> HeadHitBox;

	// ---- 企劃數值（docs/PLAN.md「客人」），在 BP_Customer 的 Details 可以改 ----
	// 企劃（achen 12/9，#33）：綠燈 35 秒＋黃燈 20 秒，共 55 秒
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	float GreenDuration = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	float YellowDuration = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	float MaxHealth = 100.f;

	// 企劃：給錯食物 → 扣分，客人直接離開
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	bool bLeaveOnWrongItem = true;

	// 企劃：入座後等幾秒才點餐。這段時間不計時（玩家還不知道要做什麼菜）。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	float OrderDelay = 3.f;

	// 企劃：餐點都收到後，坐著吃幾秒才離開。這段時間不計時、不收東西。0 = 馬上離開。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer", meta = (ClampMin = "0"))
	float EatDuration = 5.f;

	// 走路速度（公分／秒）。0 = 瞬間移動
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer", meta = (ClampMin = "0"))
	float WalkSpeed = 150.f;

	// 轉身速度（度／秒）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer", meta = (ClampMin = "1"))
	float TurnSpeed = 540.f;

	// 被打死時在地上生成的血漬（rayyo／neil 做的藍圖）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	TSubclassOf<AActor> BloodStainClass;

	// 企劃（achen 12/9 #4；12/11 #31 一局改 5 分鐘後從 5 分鐘改成 2 分鐘）：血漬放著幾秒沒清就扣餐廳評分（每灘只扣一次）。0 = 不扣。
	// 從血漬生成開始計時；血漬被拖把清乾淨（neil 的 ABloodStain::OnCleaned）就取消。遊戲暫停時不計時。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer", meta = (ClampMin = "0"))
	float BloodStainPenaltyDelay = 120.f;

	// 血漬沒清扣幾分
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer", meta = (ClampMin = "0"))
	int32 BloodStainPenalty = 5;

	// 被打倒後留幾秒才消失（播倒地動畫）。這段時間沒有碰撞、不會動。0 = 馬上消失。
	// rayyo 的 A_KnockedOut 是 0.93 秒，2 秒 = 倒下後在地上躺一下。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer", meta = (ClampMin = "0"))
	float DeathDelay = 2.f;

	// 坐著的客人離開時，先在原地站起來幾秒再開始走（rayyo 的 A_StandUp 是 0.67 秒）。0 = 馬上走。
	// 這段時間 IsMoving() 已經是 true（動畫藍圖會播站起來），只是位置不動。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer", meta = (ClampMin = "0"))
	float StandUpDelay = 0.67f;

	// 身體顏色：生成時從這裡隨機挑一個，套在 Mesh 的第 0 個材質槽（rayyo 的 MI_Customer_A～D）。
	// 空的就用模型預設的材質。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	TArray<TObjectPtr<UMaterialInterface>> BodyMaterials;

	// 身體模型：生成時從這裡隨機挑一個（男女各半，#50）。C++ 預設填好 rayyo 的 SK_Customer、SK_Customer_F
	// （同一副骨架，ABP_Customer 和所有動作、MI_Customer_A～D 都共用）。空的就用 Mesh 原本設定的模型。
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Customer")
	TArray<TObjectPtr<USkeletalMesh>> BodyMeshes;

protected:
	virtual void BeginPlay() override;

	// 客人離開時的表現。預設走回進門的位置（Spawner 的位置）再消失；被打倒的停在原地 DeathDelay 秒再消失。
	UFUNCTION(BlueprintNativeEvent, Category = "Restaurant|Customer")
	void PlayLeave(ECustomerLeaveReason Reason);

	// 被打中時的表現（打中特效、音效）。HitLocation = 膠囊表面朝向出拳的人那一側（胸口高度）。
	// 預設什麼都不做。rayyo：在 BP_Customer 覆寫這個事件，接「Spawn System at Location」放 NS_Hit
	// （藍圖用 Niagara 不需要改 .Build.cs）。
	UFUNCTION(BlueprintNativeEvent, Category = "Restaurant|Customer")
	void PlayHit(FVector HitLocation, AActor* DamageCauser);

	// 開始吃飯時的表現（播吃飯動畫、把菜放到桌上等）。預設什麼都不做；BP_Customer 可以覆寫。
	UFUNCTION(BlueprintNativeEvent, Category = "Restaurant|Customer")
	void PlayEat();

private:
	void BeginOrderDelay();
	void MoveToLocation(const FVector& Location, const FRotator& FinalRotation, bool bUseFinalRotation);
	void UpdateMovement(float DeltaSeconds);
	void OnArrived();
	void StartEating();
	void FinishEating();
	void SetMood(ECustomerMood NewMood, bool bStartTimer = true);
	void OnMoodTimerElapsed();
	void PlaceOrder();
	void ShowOrderBubble();
	void HideOrderBubble();
	void FaceBubbleToPlayer();
	void Leave(ECustomerLeaveReason Reason);
	void Die();
	void PlaceHeadHitBox();
	void SetOrderExpanded(bool bExpanded);
	FVector GetHitLocation(const AActor* DamageCauser) const;
	void ReportServed() const;
	void ReportFailed(ECustomerLeaveReason Reason) const;
	void ReportKilled() const;

	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Customer")
	ECustomerMood Mood = ECustomerMood::Green;

	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Customer")
	ERestaurantItem OrderedDish = ERestaurantItem::None;

	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Customer")
	FText OrderedDishName;

	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Customer")
	bool bWantsCoffee = false;

	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|Customer")
	float Health = 100.f;

	bool bWaiting = false;      // 計時開始了沒
	bool bSeated = false;       // 入座了沒（false = 排隊中）
	bool bDishDelivered = false;
	bool bCoffeeDelivered = false;
	bool bLeaving = false;
	bool bEating = false;
	bool bDead = false;

	// 被打倒時生成的血漬（見 GetBloodStain）
	UPROPERTY(Transient)
	TObjectPtr<AActor> BloodStain;
	bool bOrderExpanded = false;
	bool bMoving = false;
	bool bHasFinalRotation = false;
	bool bOrderWhenArrived = false;   // 走到座位才開始算點餐延遲
	bool bDestroyWhenArrived = false; // 離開：走到門口才消失
	float MoveHoldTime = 0.f;         // 開始走之前先停在原地幾秒（從座位站起來）
	FVector MoveTarget = FVector::ZeroVector;
	FRotator MoveFinalRotation = FRotator::ZeroRotator;
	FVector ExitLocation = FVector::ZeroVector; // 進門的位置，離開時走回去
	int32 SeatIndex = INDEX_NONE;
	FTimerHandle MoodTimer;
	FTimerHandle OrderTimer;
	FTimerHandle EatTimer;
};
