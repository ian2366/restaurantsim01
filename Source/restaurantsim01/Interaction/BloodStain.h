// 血漬（neil 維護，外觀由 rayyo 做）：客人被打倒時由 ian 的 ACustomer 生成（BP_Customer 的 BloodStainClass 選 BP_BloodStain）。
//
// 玩家怎麼清：物品欄選中「打掃用具」（從拖把架拿），光線指著血漬按扳機／電腦模式按 E
//   → 在 CleanDuration（0.5 秒）內慢慢消失（材質 Cleanliness 1 → 0、同時縮小）→ Destroy。拖把留在手上。
//
// 規格照 rayyo 在 #5 的說明：
//   - 用貼地的平面模型，不用 Decal（PICO 上 Decal 限制多）
//   - 生成時隨機轉 Z、隨機選一種形狀（StainMaterials 隨機挑一個，套到所有模型上）
//   - 特效（rayyo 的 NS_BloodSplat、NS_Poof、NS_CleanSparkle）：在藍圖裡加 Niagara 元件、Auto Activate 關掉、加 Tag：
//       FX_Spawn（生成時播）、FX_Poof（生成後 PoofDelay 秒播，蓋住客人消失那一刻）、FX_Clean（開始清的時候播）
//     C++ 用一般元件的 Activate 去開，不直接用 Niagara，免得要改共用的 Build.cs。
//     特效不跟著血漬縮放；清完血漬先消失，等 FXTailTime 秒讓特效播完才 Destroy。
//
// 2026-12-10 改成番茄醬（故意搞笑）：BP 的 StainMaterials 換成 neil 的 M_Neil_Ketchup（每一灘用隨機 Seed 、程式算形狀，沒有周圍的小紅點），
//   生成時番茄醬一坨一坨從身上噴出來、畫弧線落地，落地的地方一灘「啪」一下長出來；不播 NS_BloodSplat（會噴紅點）。
//
// 2026-12-10 拖地動畫（照參考影片 Hands_sweeping_kitchen_floor）：Mop 有模型（BP 選 rayyo 的 SM_Mop）就播——
//   拖把落到番茄醬上，左右來回拖 5 排（把手朝玩家）→ 拖過的地方露出青藍色濕亮的乾淨地板（WetMaterial，邊緣白泡沫）、
//   拖把頭冒泡泡、乾淨的地方閃星星 → 拖完拖把收起來，濕的地慢慢乾掉。Mop 沒有模型時照舊 CleanDuration 秒縮小消失。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "BloodStain.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UMaterialBillboardComponent;

class ABloodStain;
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBloodStainCleaned, ABloodStain*, Stain);

UCLASS(Blueprintable)
class RESTAURANTSIM01_API ABloodStain : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	ABloodStain();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	TObjectPtr<USceneComponent> Root;

	/** 血漬形狀（材質）。有填就隨機挑一個套到所有模型上；空的就用模型本身的材質 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	TArray<TObjectPtr<UMaterialInterface>> StainMaterials;

	/** 生成時隨機轉 Z */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	bool bRandomYaw = true;

	/** 生成時往下找表面貼上去：站著被打倒 → 地板；坐著被打倒 → 凳面（見 bStainOnSeat） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	bool bSnapToFloor = true;

	/** 往下找地板最多找幾公分 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "0", EditCondition = "bSnapToFloor"))
	float FloorSearchDistance = 300.f;

	/** 坐著被打倒：地板照樣一大灘，凳面上再多一小灘（SeatPool，縮到放得下、沒有周圍小醬滴）。關掉 = 只有地板 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (EditCondition = "bSnapToFloor"))
	bool bStainOnSeat = true;

	/** 從生成點上方多高開始往下找表面（cm）：要高過椅面（坐著被打倒時生成點在地板附近） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "0", EditCondition = "bSnapToFloor"))
	float SeatSearchHeight = 90.f;

	/** 貼上表面後再浮起多少（cm，世界單位） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "0"))
	float SurfaceLift = 0.3f;

	/** 比地板高多少（cm）以上的表面才算椅子 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "1", EditCondition = "bSnapToFloor"))
	float SeatMinHeight = 20.f;

	/** 一灘（含尖角）原本大約多大的半徑（cm）；在椅子上會縮到椅面放得下 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "1"))
	float StainRadius = 45.f;

	/** 材質上周圍小醬滴的開關參數（M_Neil_Ketchup：1 = 有、0 = 沒有） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup")
	FName SpatterParameterName = TEXT("Spatter");

	/** 凳面上那一小灘（坐著被打倒才顯示；跟地板那灘一起清） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup")
	TObjectPtr<UStaticMeshComponent> SeatPool;

	/** 坐著被打倒、凳面上也有番茄醬（BeginPlay 之後才知道） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain")
	bool IsOnSeat() const { return bOnSeat; }

	/**
	 * 給 ian 的座位分配用：這個座位上有沒有還沒清掉的番茄醬（坐著被打倒留下的凳面那灘）。
	 * SeatLocation 填座位的位置（Seats 的 SeatPoint），只比水平距離。清乾淨（IsCleaned）就不算。
	 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain", meta = (WorldContext = "WorldContextObject"))
	static bool IsSeatStained(const UObject* WorldContextObject, FVector SeatLocation, float Radius = 40.f);

	/** 番茄醬清乾淨的那一刻（特效可能還在播）。ian 可以接這個，讓排隊的客人馬上入座 */
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|BloodStain")
	FOnBloodStainCleaned OnCleaned;

	/** 生成時隨機大小（最小、最大） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	FVector2D RandomScaleRange = FVector2D(0.85f, 1.2f);

	/** 材質上的乾淨程度參數：1 = 髒、0 = 乾淨 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	FName CleanlinessParameterName = TEXT("Cleanliness");

	/** 清掉要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain", meta = (ClampMin = "0.01"))
	float CleanDuration = 0.5f;

	/** 清的時候整片一起縮小（rayyo 的材質會自己從邊緣消失，可以關掉） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain")
	bool bShrinkWhileCleaning = true;

	/** 生成後幾秒播 FX_Poof（客人倒地到消失的時間，ian 的 DeathDelay 2 秒，煙要早一點） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|FX", meta = (ClampMin = "0"))
	float PoofDelay = 1.75f;

	/** 清完之後等幾秒才 Destroy，讓 FX_Clean 播完 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|FX", meta = (ClampMin = "0"))
	float FXTailTime = 0.7f;

	// ---- 番茄醬（2026-12-10 neil：血漬改成真的番茄醬，故意搞笑） ----

	/** 材質上的隨機形狀參數（M_Neil_Ketchup 用 Seed 擺出不同形狀的一灘） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup")
	FName SeedParameterName = TEXT("Seed");

	/** 一灘「啪」一下噴出來要幾秒（從 0 長到稍微超過、再彈回原本大小） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup", meta = (ClampMin = "0.01"))
	float SplatGrowTime = 0.25f;

	/** 噴出來時多長出去多少再彈回來（0.15 = 15%） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup", meta = (ClampMin = "0"))
	float SplatOvershoot = 0.15f;

	/** 噴出來的番茄醬有幾坨（從身上噴出、畫弧線落進那一灘，落地就併進去，地上不留點點） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup", meta = (ClampMin = "0", ClampMax = "8"))
	int32 SquirtBlobCount = 7;

	/** 從離地多高噴出來（cm，大約客人身體被打到的高度） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup", meta = (ClampMin = "0"))
	float SquirtHeight = 70.f;

	/** 弧線往上多拱多少（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup", meta = (ClampMin = "0"))
	float SquirtArc = 30.f;

	/** 每一坨飛多久（秒）；一灘等第一坨落地才開始長 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup", meta = (ClampMin = "0.01"))
	float SquirtFlightTime = 0.28f;

	/** 幾坨在多少秒內陸續噴完（一股一股的感覺） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup", meta = (ClampMin = "0"))
	float SquirtSpread = 0.2f;

	/** 每一坨大小（直徑 cm，最小、最大） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup")
	FVector2D SquirtBlobSize = FVector2D(5.f, 9.f);

	/** 落點離中間最遠多少（cm），要落在那一灘裡面 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup", meta = (ClampMin = "0"))
	float SquirtLandRadius = 40.f;

	/** 噴出來那幾坨的材質，要有 Color 參數：M_Neil_ToonKetchupBlob（卡通平塗） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup")
	TObjectPtr<UMaterialInterface> SquirtMaterial;

	/** 噴出來那幾坨的顏色（跟 M_Neil_Ketchup 一樣的卡通番茄紅） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Ketchup")
	FLinearColor SquirtColor = FLinearColor(0.3f, 0.003f, 0.005f);

	// ---- 拖地動畫 ----

	/** 拖把（BP 選 rayyo 的 SM_Mop：軸心在拖把頭底部、把手朝 +Z）。沒有模型 = 不播拖地動畫 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop")
	TObjectPtr<UStaticMeshComponent> Mop;

	/** 拖過的地方露出來的濕亮地板（平面，材質 WetMaterial） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop")
	TObjectPtr<UStaticMeshComponent> WetSheen;

	/** 濕地板材質，要有 Progress（0～1，拖到哪）、Fade（1 → 0 乾掉）參數：M_Neil_WetSwipe */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop")
	TObjectPtr<UMaterialInterface> WetMaterial;

	/** 星星（面向鏡頭的四角星），要有 Glow 參數：M_Neil_Sparkle */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop")
	TObjectPtr<UMaterialInterface> SparkleMaterial;

	/** 泡泡（球），要有 Glow 參數：M_Neil_Bubble */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop")
	TObjectPtr<UMaterialInterface> BubbleMaterial;

	/** 拖把落下來要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop", meta = (ClampMin = "0.01"))
	float MopInTime = 0.2f;

	/** 來回拖 5 排要幾秒（拖完番茄醬就算清乾淨）。2026-12-10 neil：拖快一點、多拖幾下 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop", meta = (ClampMin = "0.1"))
	float MopStrokeTime = 1.5f;

	/** 拖完拖把收起來要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop", meta = (ClampMin = "0.01"))
	float MopOutTime = 0.3f;

	/** 拖完後濕地板亮多久、再花多久乾掉 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop", meta = (ClampMin = "0"))
	float WetHoldTime = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop", meta = (ClampMin = "0.01"))
	float WetFadeTime = 0.8f;

	/** 把手往玩家那邊斜幾度（0 = 直立） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop", meta = (ClampMin = "0", ClampMax = "80"))
	float MopLean = 50.f;

	/** 拖的範圍（cm，半徑）：0 = 照番茄醬大小自動算 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop", meta = (ClampMin = "0"))
	float MopAreaRadius = 0.f;

	/** 錄影／截圖用：生成後幾秒自動開始清（沒有玩家時當作玩家站在 -Y 那邊）。0 = 不自動清，正式關卡留 0 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|BloodStain|Mop", meta = (ClampMin = "0"))
	float DemoCleanDelay = 0.f;

	/** 正在播拖地動畫（從開始拖到濕地板乾掉） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain|Mop")
	bool IsMopping() const { return bMopping; }

	/** 拖到哪了（0～1，5 排都拖完 = 1） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain|Mop")
	float GetMopProgress() const { return MopProgress; }

	/** 看得到幾顆星星、幾顆泡泡（測試用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain|Mop")
	int32 GetVisibleSparkleCount() const;

	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain|Mop")
	int32 GetVisibleBubbleCount() const;

	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain|Ketchup")
	bool IsSplatting() const;

	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain")
	bool IsBeingCleaned() const { return bCleaning; }

	/** 血漬本身清乾淨了（特效可能還在播） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|BloodStain")
	bool IsCleaned() const { return bCleaning && CleanTimeLeft <= 0.f; }

	/** 生成時呼叫：藍圖在這裡播 NS_BloodSplat、NS_Poof */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|BloodStain")
	void OnStainSpawned();

	/** 開始清的那一刻呼叫：藍圖在這裡播 NS_CleanSparkle */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|BloodStain")
	void OnCleaningStarted();

	// ---- IRestaurantInteractable ----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> StainMIDs;

	FVector BaseScale = FVector::OneVector;
	bool bOnSeat = false;
	float SeatFit = 1.f; // 凳面那灘縮小的倍數
	float SeatWorldZ = 0.f;
	float CleanTimeLeft = 0.f;
	float TailLeft = 0.f;
	float PoofTimeLeft = -1.f; // < 0 = 不用播或已經播了
	bool bCleaning = false;

	/** 噴出來的那幾坨（建構時先建好 8 個，用不到的藏起來；沒有碰撞，不套一灘的材質） */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> SquirtBlobs;

	/** 一灘本身的模型（BP 的 Pool）和它原本的大小，噴出來的動畫用 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> StainMeshes;
	TArray<FVector> StainMeshBaseScales;

	float SplatTime = 1000.f; // 生成後經過幾秒（大數字 = 不在噴的動畫裡）
	struct FSquirt
	{
		FVector Start;
		FVector End;
		float Launch = 0.f; // 第幾秒噴出
		float Size = 6.f;   // 直徑 cm
	};
	TArray<FSquirt> Squirts;

	bool IsSquirtBlob(const UActorComponent* Comp) const { return SquirtBlobs.Contains(Comp); }
	bool IsMopPart(const UActorComponent* Comp) const { return Comp == Mop || Comp == WetSheen; }

	// ---- 拖地動畫 ----
	bool bMopping = false;
	float CleanElapsed = 0.f;
	float MopProgress = 0.f;
	FVector MopCenter = FVector::ZeroVector;
	FVector MopF = FVector::XAxisVector;  // 往玩家那邊（水平）
	FVector MopU = FVector::YAxisVector;  // 左右拖的方向
	float MopRadius = 40.f;
	FVector MopBaseScale = FVector::OneVector;
	FVector LastMopHead = FVector::ZeroVector;
	float BubbleAccum = 0.f;
	float SparkleAccum = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WetMID;

	struct FMopFx
	{
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		float Age = 0.f;
		float Life = -1.f; // < 0 = 沒在用
		float Size = 5.f;
	};
	TArray<FMopFx> SparkleState;
	TArray<FMopFx> BubbleState;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialBillboardComponent>> Sparkles;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SparkleMIDs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Bubbles;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BubbleMIDs;

	FTimerHandle DemoCleanTimer;
	void StartMopping(const APawn* InteractingPawn);
	void UpdateMopping(float DeltaSeconds);
	/** 拖到 Progress（0～1）時拖把頭在哪（WetSheen 的 UV：x 左右、y 遠到近） */
	FVector2D MopHeadUV(float Progress) const;
	FVector MopUVToWorld(const FVector2D& UV) const;
	void SpawnMopFx(TArray<FMopFx>& States, const FVector& Pos, const FVector& Vel, float Life, float Size);
	void UpdateMopFx(float DeltaSeconds);
	bool HasLiveMopFx() const;
	void UpdateSplat();

	/** 打開有這個 Tag 的元件（Niagara 等特效） */
	void ActivateTagged(FName Tag);

	/** 貼到正下方最低的靜態物件表面（地板），跳過凳子、桌子 */
	void SnapToFloor();

	/** 血漬只讓射線（Visibility）點得到，不擋玩家和客人 */
	void SetupCollision();
};
