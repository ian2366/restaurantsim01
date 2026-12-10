// 前處理站（neil 維護）：砧板切蔥、水槽洗菜共用這個類別，差別只在 Kind。
//
// 玩家怎麼用（接 alex 的互動系統，光線指著按扳機／電腦模式按 E）：
//   - 砧板（Kind = Chop）：物品欄選中「蔥」，按 ActionsRequired 次（預設 3 刀）→ 那格變成「蔥末」
//   - 水槽（Kind = Wash）：選中「菜」→「洗過的菜」。碗的系統已經刪掉（achen 決定，#31），水槽不收碗
//   - 中途換成別的東西，進度從頭算
//   - 手上選的不是蔥／菜也可以按：自動到物品欄找那一格、選起來處理；物品欄都沒有就提示「需要蔥」
//   結果照 alex 的 URestaurantRecipeLibrary::GetChoppedResult／GetWashedResult，規則改那邊就好。
//
// 手感（每按一下）：
//   - 「ActionAnim」元件（菜刀、水龍頭把手）動一下；bSnappyAnim 時是「快速剁下、慢慢抬起」
//   - 剁下去的那一刻（Impact）：Tag「Squash」的元件（砧板）被壓扁再彈回、食材跳一下、
//     碎屑噴出來（Debris）、手把震動
//   - ItemDisplay 顯示正在處理的食材（rayyo 的模型）；切的時候會越切越短，旁邊的 ResultPile（蔥末）越堆越多
//   - 水槽：洗一下但洗比較久；水一直流在菜上，菜在水裡翻動、髒污慢慢沖掉、變濕亮並換成帶水珠的模型（ItemOverlayMaterial）
//     洗的時候不能再放下一個（CanInteract = false），洗完成品才飛出去
//   - 砧板連剁（ChopsPerAction > 1）：一下快速剁好幾刀，刀沿著蔥往前推（bKnifeFollowsCut），
//     每刀切下蔥花圈（SliceMesh），有的黏在刀面上再掉，躺在砧板上越堆越多，取代 ResultPile
//   - 處理好：成品從站上彈出來飛向玩家（AItemFlyout）
//
// 藍圖外觀怎麼接（不用寫藍圖節點，元件加 Tag 就好）：
//   - Tag「ActionAnim」：每按一次就動一下（位移 ActionAnimOffset、旋轉 ActionAnimRotation）
//   - Tag「DuringAction」：只有動作進行的那一下才看得到，例如水柱
//   - Tag「Squash」：剁下去時壓扁一下，例如砧板
//   - Tag「While_<物品>」：正在處理那個物品時才看得到（ItemDisplay 之外的額外裝飾）
//   - Tag「StreamSource」：水流的位置（元件頂端出水、底端是水槽底）。bStreamColumn 時它本身就是水柱（伸縮到菜頂），
//     否則不顯示、水是一顆顆落下的水滴（StreamDropsPerSecond）

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "FoodProcessorStation.generated.h"

class UMaterialInterface;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EFoodProcessKind : uint8
{
	Chop UMETA(DisplayName = "切（砧板）"),
	Wash UMETA(DisplayName = "洗（水槽）"),
};

UCLASS(Blueprintable)
class RESTAURANTSIM01_API AFoodProcessorStation : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	AFoodProcessorStation();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Station")
	TObjectPtr<USceneComponent> Root;

	/** 正在處理的食材（模型自動換成 rayyo 的 SM_Ing_*）。在藍圖裡移到砧板／水槽上的位置 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Station")
	TObjectPtr<UStaticMeshComponent> ItemDisplay;

	/** 切好的成品越堆越多（砧板的蔥末）。在藍圖裡移到砧板旁邊 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Station")
	TObjectPtr<UStaticMeshComponent> ResultPile;

	/** 水柱打在菜頂上的那一層水罩（水槽）。在藍圖給模型和水的材質；沒模型就不顯示 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Station")
	TObjectPtr<UStaticMeshComponent> WaterCrown;

	/** 水槽底的淺水（有漣漪）。在藍圖給模型、材質、位置；水在流的時候才出現。
	 *  材質有 Scalar 參數 RippleU／RippleV 的話，會自動設成水柱落下的位置（漣漪從那裡擴散） */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Station")
	TObjectPtr<UStaticMeshComponent> PoolSurface;

	/** 砧板還是水槽 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station")
	EFoodProcessKind Kind = EFoodProcessKind::Chop;

	/** 要按幾下才處理好（砧板 3 刀、水槽 1 下） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station", meta = (ClampMin = "1"))
	int32 ActionsRequired = 3;

	// ---- 動作 ----

	/** 「ActionAnim」元件每按一下動多久（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0.01"))
	float ActionAnimDuration = 0.25f;

	/** 動作播完後，「DuringAction」元件（水柱、泡泡）再留幾秒才收起來；連續按的話會一直留著（水槽的水不會一閃就沒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0"))
	float DuringActionHold = 0.f;

	/** 「ActionAnim」元件動作最大的那一刻的位移（相對原位置） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	FVector ActionAnimOffset = FVector(0.f, 0.f, -8.f);

	/** 「ActionAnim」元件動作最大的那一刻的旋轉（相對原角度） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	FRotator ActionAnimRotation = FRotator::ZeroRotator;

	/** 勾：快速到底（Impact）再慢慢回來（剁刀）；不勾：平順來回（水龍頭） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	bool bSnappyAnim = true;

	/** 動作進行到幾成時算「打到」（0~1），這時候噴碎屑、壓扁、震動 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0", ClampMax = "1"))
	float ImpactTime = 0.25f;

	/** 刀碰到食材的位置（動作幅度的幾成，0 = 不停頓）。碰到後會「卡住、慢慢壓」再一口氣切斷，像真的有阻力 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0", ClampMax = "0.95"))
	float ContactAlpha = 0.f;

	/** 動作進行到幾成時碰到食材（0~1，要小於 ImpactTime） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0", ClampMax = "1"))
	float ContactTime = 0.12f;

	/** 按一下連剁幾刀（照參考影片：刀快速連剁、一路往蔥尾推進）。1 = 一下一刀（舊的手感）。
	 *  連剁時每一刀都在 ActionAnimDuration 裡平分時間，ImpactTime／ContactTime 改成「每一刀」裡的比例 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop", meta = (ClampMin = "1", ClampMax = "12"))
	int32 ChopsPerAction = 1;

	/** 勾：「ActionAnim」元件（刀）沿著食材移動，每一刀都剁在目前的切口上 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop")
	bool bKnifeFollowsCut = false;

	/** 刀刃對準切口時再往前（往還沒切的那邊）偏幾公分，用來對齊刀刃 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop")
	float KnifeCutOffset = 0.f;

	/** 每一刀切下來的蔥花片：模型（空的就用 DebrisMesh）。片會先黏在刀面上一下再掉，落在砧板上越堆越多 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop")
	TObjectPtr<UStaticMesh> SliceMesh;

	/** 蔥花片材質（空的就用 DebrisMaterial） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop")
	TObjectPtr<UMaterialInterface> SliceMaterial;

	/** 每一刀切下幾片（0 = 不切片，用舊的碎屑） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop", meta = (ClampMin = "0", ClampMax = "4"))
	int32 SlicesPerChop = 0;

	/** 蔥花片厚度（公分）；直徑自動跟食材一樣粗 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop", meta = (ClampMin = "0.05"))
	float SliceThickness = 0.5f;

	/** 蔥花片黏在刀面上被帶起來的機率（0~1） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop", meta = (ClampMin = "0", ClampMax = "1"))
	float SliceStickChance = 0.35f;

	/** 每一刀剁到時從刀口往外射的卡通速度線條數（0 = 不要） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop", meta = (ClampMin = "0", ClampMax = "8"))
	int32 ImpactLineCount = 0;

	/** 速度線材質（不受光；場景偏白，用深色才看得到）；模型用 SliceMesh（圓柱） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Chop")
	TObjectPtr<UMaterialInterface> ImpactLineMaterial;

	// ---- 食材顯示 ----

	/** 食材模型最長邊（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	float ItemDisplaySize = 22.f;

	/** 勾：每按一下食材變短（切）。剩下的長度最後是 1 - ShrinkAmount */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	bool bShrinkItemWithProgress = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0", ClampMax = "0.95"))
	float ShrinkAmount = 0.7f;

	/** 勾：第一下之後食材就顯示成成品的模型（水槽：沖到水就換成 rayyo 帶水珠的「洗過的菜」，水附著在菜上） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	bool bShowResultMeshAfterFirstAction = false;

	/** 疊在食材上的材質（Overlay，不改 rayyo 的材質）。要有 Scalar 參數「Dirt」（髒污，0~1）和「Wet」（濕亮，0~1）：
	 *  沒處理時 Dirt = 1、Wet = 0；每下 Dirt 少一截，第一下之後 Wet = 1。空的就不疊（砧板） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	TObjectPtr<UMaterialInterface> ItemOverlayMaterial;

	/** 髒污／濕亮每秒最多變多少（1.2 = 洗掉一半髒污約 0.4 秒，看得到髒污被沖掉） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0.1"))
	float OverlayFadeSpeed = 1.2f;

	/** 每按一下食材晃動的角度（洗的時候在水裡翻動） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	FRotator ItemWobble = FRotator::ZeroRotator;

	/** 一次動作裡食材來回翻動幾次（洗久一點時要多翻幾次才像在搓洗） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "1"))
	int32 ItemWobbleCycles = 1;

	/** Impact 時食材往上跳幾公分 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	float ItemHop = 3.f;

	/** 勾：顯示越堆越多的成品（ResultPile） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	bool bShowResultPile = true;

	/** 成品堆最後的大小（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	float ResultPileSize = 10.f;

	// ---- Impact ----

	/** 「Squash」元件和食材被壓扁的程度（0.15 = 高度剩 85%） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	float SquashAmount = 0.15f;

	/** 每一下噴幾個碎屑；處理好那一下加倍 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0", ClampMax = "24"))
	int32 DebrisPerAction = 6;

	/** 碎屑大小（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	float DebrisSize = 2.5f;

	/** 碎屑形狀（在 DebrisSize 之後再各軸縮放，例如 (1,1,0.35) 是扁扁的蔥花圈） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	FVector DebrisShape = FVector(1.f, 1.f, 1.f);

	/** 碎屑噴出速度（公分/秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	float DebrisSpeed = 170.f;

	/** 碎屑沿著飛行方向拉長的程度（水滴用，速度越快越長，落地時壓扁一下）；0 = 不拉長、改成亂轉 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0", ClampMax = "3"))
	float DebrisStretch = 0.f;

	/** 碎屑模型；空的就用成品模型（蔥末） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	TObjectPtr<UStaticMesh> DebrisMesh;

	/** 碎屑材質；空的就用模型原本的（例如水槽給水滴材質） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	TObjectPtr<UMaterialInterface> DebrisMaterial;

	// ---- 水流（水槽）----

	/** 水流每秒落下幾顆水滴；0 = 沒有水流（砧板）。水從 Tag「StreamSource」元件的頂端流到食材上（沒食材就流到元件底部），動作期間＋DuringActionHold 一直流 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream", meta = (ClampMin = "0", ClampMax = "120"))
	float StreamDropsPerSecond = 0.f;

	/** 水滴大小（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream")
	float StreamDropSize = 1.4f;

	/** 水滴流出的初速（公分/秒，往下） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream")
	float StreamSpeed = 60.f;

	/** 水滴越掉越快時拉長的程度（連起來像一條會晃的水流） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream", meta = (ClampMin = "0", ClampMax = "6"))
	float StreamStretch = 3.f;

	/** 水流左右晃動的幅度（公分） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream")
	float StreamSway = 0.6f;

	/** 勾：「StreamSource」元件本身就是一條連續的水柱（伸縮到菜頂、會晃），水滴改成從打到菜的地方往外甩的水花 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream")
	bool bStreamColumn = false;

	/** 水柱粗細晃動的幅度（0.1 = ±10%） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream", meta = (ClampMin = "0", ClampMax = "0.5"))
	float StreamColumnWobble = 0.1f;

	/** 水花甩出去的速度（公分/秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream")
	float SplashSpeed = 90.f;

	/** 最後一下打到之前，食材往上升幾公分（洗好的菜從水裡被拿起來）；0 = 不升 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	float ItemLiftHeight = 0.f;

	/** 上升花幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0.05"))
	float ItemLiftDuration = 0.4f;

	/** 水滴材質；空的就用 DebrisMaterial */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream")
	TObjectPtr<UMaterialInterface> StreamMaterial;

	/** 水滴模型；空的就用 DebrisMesh */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Stream")
	TObjectPtr<UStaticMesh> StreamMesh;

	/** 手把震動強度（0~1） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback", meta = (ClampMin = "0", ClampMax = "1"))
	float ImpactRumble = 0.5f;

	/** 每一下的音效（之後有素材再接） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	TObjectPtr<USoundBase> ActionSound;

	/** 處理好的音效 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Feedback")
	TObjectPtr<USoundBase> CompleteSound;

	// ---- 測試用 ----

	/** 示範模式：不是「無」時，遊戲開始後每 DemoInterval 秒自己處理一次這個物品（看手感用，正式關卡保持「無」） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Debug")
	ERestaurantItem DemoItem = ERestaurantItem::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Debug", meta = (ClampMin = "0.1"))
	float DemoInterval = 1.f;

	/** 示範模式的播放速度（0.1 = 慢 10 倍，方便看清楚每一刀） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Station|Debug", meta = (ClampMin = "0.01", ClampMax = "1"))
	float DemoTimeDilation = 1.f;

	/** 這個站能把 Item 處理成什麼；不能處理回傳 None */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Station")
	ERestaurantItem GetResultFor(ERestaurantItem Item) const;

	/** 正在處理的物品（沒有是 None） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Station")
	ERestaurantItem GetInProgressItem() const { return InProgressItem; }

	/** 已經按了幾下 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Station")
	int32 GetProgress() const { return Progress; }

	/** 站上食材目前的髒污程度（0~1，畫面上的值，會慢慢變） */
	float GetItemDirt() const { return ItemDirt; }

	/** 站上食材目前的濕亮程度（0~1） */
	float GetItemWet() const { return ItemWet; }

	/** 砧板上（含黏在刀上、正在掉）的蔥花片數（測試用） */
	int32 GetSliceCount() const;

	/** 連剁模式下畫面上已經剁了幾刀（測試用） */
	int32 GetShownChops() const { return ShownChops; }

	/** 畫面上正在流的水滴數（測試用） */
	int32 GetStreamDropCount() const;

	/** 每按一下（還沒處理好）時呼叫 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|Station")
	void OnActionPerformed(ERestaurantItem Item, int32 NewProgress, int32 Required);

	/** 處理好的那一下呼叫 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|Station")
	void OnProcessed(ERestaurantItem Input, ERestaurantItem Output);

	// ---- IRestaurantInteractable（alex 的互動介面）----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	/** 碎屑狀態，跟 DebrisComponents 同一個索引 */
	struct FDebris
	{
		FVector Velocity = FVector::ZeroVector;
		FRotator Spin = FRotator::ZeroRotator;
		float Life = 0.f;
		float MaxLife = 0.f;
		FVector Scale = FVector::OneVector;
		float FloorZ = 0.f;
		float Splat = 0.f; // 落地壓扁剩下的秒數
		float Stretch = 0.f;   // 沿速度拉長的程度
		float SpeedRef = 1.f;  // 拉長用的參考速度
		bool bStream = false;  // 水流的水滴（打到東西會濺開）
		bool bSplash = false;  // 水花／滴水（落到水面就消失）
		bool bSlice = false;   // 蔥花片：黏刀 → 掉下 → 平躺在砧板上不消失
		bool bResting = false; // 蔥花片已經躺平（不用再 Tick）
		bool bLine = false;    // 速度線：從 Origin 沿 Velocity 方向射出去、縮掉
		float StickLeft = 0.f; // 還要黏在刀上幾秒
		FTransform StickLocal; // 黏在刀上時相對刀的位置
		FQuat RestRot = FQuat::Identity;
		float RestZ = 0.f;
	};

	/** 要處理哪一個：手上選的能處理就用它；不行就到玩家物品欄找（優先找正在處理的那種）。
	 *  OutSlot = 物品欄的格子（用手上的就是 INDEX_NONE）；都沒有回傳 None */
	ERestaurantItem ResolveItem(APawn* Pawn, ERestaurantItem HeldItem, int32& OutSlot) const;
	/** 這個站收什麼（提示「需要蔥」用） */
	ERestaurantItem GetAcceptedItem() const;
	void StartAction(bool bFinal);
	/** 連剁模式：每一刀打到時（最後一刀再呼叫 OnImpact） */
	void OnSubChop();
	/** 切掉幾成（0~1），連剁時照刀數算 */
	float GetCutFraction(int32 Chops) const;
	/** 切了 Chops 刀之後切口的世界座標（食材中心線上）；Axis 回傳食材長軸（往還沒切的那邊） */
	bool GetCutFront(int32 Chops, FVector& OutFront, FVector& OutAxis) const;
	void SpawnSlices(int32 Count);
	void SpawnImpactLines();
	void ClearSlices();
	/** 連剁時刀要沿食材移動多少（世界座標） */
	FVector GetKnifeTravelTarget() const;
	void OnImpact();
	void ApplyAnim(float Alpha);
	void UpdateItemTransforms(float T);
	void RefreshWhileVisibility();
	void RefreshItemDisplay();
	void SpawnDebris(int32 Count);
	void TickDebris(float DeltaSeconds);
	void TickSlice(FDebris& D, UStaticMeshComponent* Comp, float DeltaSeconds);
	void SpawnStreamDrop();
	/** 水花（從水柱打到的地方往外甩）或滴水（Down = true，從菜底往下滴） */
	void SpawnSplashDrop(const FVector& From, bool bDown);
	/** 水柱伸縮到菜頂、晃動；水罩、淺水跟著顯示。bOn = false 時全部收起來 */
	void UpdateStreamColumn(bool bOn);
	/** 水柱打到的高度（菜頂，沒菜就水面／水槽底） */
	float GetStreamContactZ() const;
	/** 食材往上升了幾公分（最後被拿起來） */
	float GetItemLift(float T) const;
	/** 動作進行中（0~1）：髒污照進度慢慢沖掉、菜變濕、過一半換成帶水珠的模型 */
	void UpdateOverlayDuringAction(float T);
	float GetAnimAlpha(float T) const;
	/** 依進度算出髒污／濕亮的目標值；bSnap = 直接跳到（換新食材時） */
	void UpdateOverlayTargets(bool bSnap);
	/** 髒污／濕亮往目標移動；回傳 true = 還在變 */
	bool TickOverlay(float DeltaSeconds);
	void ApplyOverlayParams();

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> OverlayMID;
	float ItemDirt = 1.f;
	float ItemWet = 0.f;
	float TargetDirt = 1.f;
	float TargetWet = 0.f;
	/** 這次動作開始時已經做了幾成（髒污從這裡沖到下一格） */
	float ActionStartDone = 0.f;
	/** 動作做到一半就顯示帶水珠的模型 */
	bool bShowWetMesh = false;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> StreamSource;
	bool bStreamOn = false;
	FVector StreamBaseRel = FVector::ZeroVector;    // 水柱元件原本的相對位置
	FVector StreamBaseScale = FVector::OneVector;
	float StreamBaseHalfLen = 0.f;                   // 水柱原本長度的一半（世界單位）
	FVector CrownBaseScale = FVector::OneVector;
	float DripAccum = 0.f;
	float StreamAccum = 0.f;
	float StreamClock = 0.f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> AnimComponents;
	TArray<FTransform> AnimBaseTransforms;
	/** 各「ActionAnim」元件原本的中心（站的本地座標），刀對準切口用 */
	TArray<FVector> AnimBaseCenters;
	FVector KnifeTravel = FVector::ZeroVector; // 世界座標
	/** 這次動作已經剁了幾刀（連剁） */
	int32 ChopsInAction = 0;
	/** 畫面上一共剁了幾刀（連剁，換食材或做好時歸零） */
	int32 ShownChops = 0;
	/** 連剁時目前這一刀的進度（0~1）和是否已經打到 */
	float SubT = 1.f;
	bool bSubImpacted = true;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> DuringActionComponents;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> SquashComponents;
	TArray<FVector> SquashBaseScales;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> DebrisComponents;
	TArray<FDebris> Debris;

	FTransform ItemDisplayBase;
	FTransform ResultPileBase;

	TWeakObjectPtr<APawn> LastPawn;
	ERestaurantItem InProgressItem = ERestaurantItem::None;
	/** 剛處理好、還在播最後一刀動畫的食材（動畫播完才隱藏） */
	ERestaurantItem FinishingItem = ERestaurantItem::None;
	ERestaurantItem FinishingResult = ERestaurantItem::None;
	int32 Progress = 0;
	/** 畫面上已經切了幾刀（Impact 時才更新，動作跟畫面同步） */
	int32 ShownCuts = 0;
	float AnimTime = -1.f;     // < 0：沒在播
	float HoldLeft = 0.f;      // 動作播完後「DuringAction」元件還要留幾秒
	bool bImpactDone = false;
	bool bContactDone = false;
	bool bFinalAction = false;
	float SquashTime = -1.f;
	float CurrentSquash = 0.f;
	FTimerHandle DemoTimer;
};
