// 組裝區（neil 維護）：把前處理好的食材一個一個放進去，湊齊配方就變成料理。
//
// 玩家怎麼用（光線指著按扳機／電腦模式按 E）：
//   - 物品欄選中食材 → 放進組裝區（那格變空）。只收「還湊得出某道菜」的食材，亂放會放不進去
//   - 湊齊配方（照 alex 的 URestaurantRecipeLibrary::FindDish）→ 食材消失，變成那道菜
//   - 空手 → 拿走做好的菜；還沒做好的話，拿回最後放進去的食材
//
// 藍圖外觀：
//   - IngredientDisplay0～2：放進去的食材顯示在這三個位置（在藍圖裡移動它們決定位置）
//   - DishDisplay：做好的菜顯示在這裡
//   - DishBowl：菜底下的碗（掛在 DishDisplay 底下，在藍圖選碗的模型）。rayyo 的菜只有食物、軸心在碗底（#6），
//     碗和菜放同一個位置就剛好裝在碗裡，跟客人桌上一樣
//   - ItemLooks：每種物品用什麼模型、材質、大小顯示。之後換成 rayyo 的模型只要改這張表
//
// 合成動畫（2026-12-10 neil，照參考影片 Ingredients_combining_into_gourmet，壓成 CombineDuration 2 秒）：
//   食材飄起來 → 繞著中間螺旋轉（越轉越快、越靠近），後面拖金色光點 → 縮進中間、金光爆開＋放射光芒
//   → 碗和菜從光裡彈出來、周圍一圈亮點散掉。播的時候組裝區不能操作（跟水槽一樣），播完才能拿菜。
//   光點、強光都是一般的 StaticMesh 元件＋GlowMaterial（M_Neil_GoldGlow），不用 Niagara（免得改共用的 Build.cs）。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "AssemblyStation.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** 物品放在檯面上時的樣子 */
USTRUCT(BlueprintType)
struct FRestaurantItemLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** 不填就用模型本身的材質 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant")
	TObjectPtr<UMaterialInterface> Material = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant")
	FVector Scale = FVector(0.1f);

	/** 相對顯示位置再偏移多少（例如讓扁的東西貼著檯面） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant")
	FVector Offset = FVector::ZeroVector;
};

UCLASS(Blueprintable)
class RESTAURANTSIM01_API AAssemblyStation : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	AAssemblyStation();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly")
	TObjectPtr<UStaticMeshComponent> IngredientDisplay0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly")
	TObjectPtr<UStaticMeshComponent> IngredientDisplay1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly")
	TObjectPtr<UStaticMeshComponent> IngredientDisplay2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly")
	TObjectPtr<UStaticMeshComponent> DishDisplay;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly")
	TObjectPtr<UStaticMeshComponent> DishBowl;

	/** 每種物品在檯面上的樣子 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly")
	TMap<ERestaurantItem, FRestaurantItemLook> ItemLooks;

	/** 菜做好時「彈一下」多久（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly", meta = (ClampMin = "0.01"))
	float DishPopDuration = 0.35f;

	// ---- 合成動畫 ----

	/** 整段合成動畫幾秒（0 = 不播，直接出菜） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "0"))
	float CombineDuration = 2.f;

	/** 食材一開始飄多高（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine")
	float CombineLiftHeight = 12.f;

	/** 螺旋轉圈的中心在菜上方多高（cm），金光也在這裡爆開 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine")
	float CombineOrbitHeight = 26.f;

	/** 轉圈一開始的半徑（cm，最少） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "1"))
	float CombineOrbitRadius = 16.f;

	/** 轉幾圈 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "0"))
	float CombineTurns = 2.2f;

	/** 光點、強光、放射光芒用的材質，要有 Color、Glow 參數：M_Neil_GoldGlow */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine")
	FLinearColor GlowColor = FLinearColor(1.f, 0.6f, 0.08f);

	/** 光點用的模型（球） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine")
	TObjectPtr<UStaticMesh> SparkMesh;

	/** 放射光芒用的模型（圓柱） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine")
	TObjectPtr<UStaticMesh> RayMesh;

	/** 菜出來之後，碗周圍繼續閃幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "0"))
	float RevealSparkleTime = 0.8f;

	/** 光帶多粗（cm）、留多久（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "0.1"))
	float TrailWidth = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "0.01"))
	float TrailLife = 0.4f;

	/** 每個食材每秒在光帶旁邊多撒幾個亮點 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "0"))
	float SparkRate = 30.f;

	/** 光點活多久（秒）、多大（直徑 cm） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "0.01"))
	float SparkLife = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "0.1"))
	float SparkSize = 2.6f;

	/** 金光爆開最大多大（直徑 cm）、放射光芒多長（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "1"))
	float FlashSize = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine", meta = (ClampMin = "1"))
	float RayLength = 38.f;

	/** 錄影／截圖用：開始遊戲 DemoDelay 秒後自動把這些食材放進去（之後每 DemoInterval 秒重播一次，0 = 只一次）。正式關卡留空 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine|Demo")
	TArray<ERestaurantItem> DemoIngredients;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine|Demo", meta = (ClampMin = "0"))
	float DemoDelay = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine|Demo", meta = (ClampMin = "0"))
	float DemoInterval = 0.f;

	/** 金光中間那顆球 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|Assembly|Combine")
	TObjectPtr<UStaticMeshComponent> Flash;

	/** 正在播合成動畫（不能操作） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Assembly|Combine")
	bool IsCombining() const { return CombineTime >= 0.f; }

	/** 現在看得到幾個光點（測試用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Assembly|Combine")
	int32 GetVisibleSparkCount() const;

	/** 現在看得到幾道放射光芒（測試用） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Assembly|Combine")
	int32 GetVisibleRayCount() const;

	UFUNCTION(BlueprintPure, Category = "Restaurant|Assembly")
	const TArray<ERestaurantItem>& GetContents() const { return Contents; }

	/** 做好、還沒拿走的菜（沒有是 None） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Assembly")
	ERestaurantItem GetReadyDish() const { return ReadyDish; }

	/** 現在放 Item 進去，還湊不湊得出某道菜 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Assembly")
	bool CanAccept(ERestaurantItem Item) const;

	/** 放進去或拿出來之後呼叫，藍圖可以加音效 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|Assembly")
	void OnContentsChanged();

	/** 湊齊配方、變成菜的那一刻呼叫，藍圖可以加特效 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Restaurant|Assembly")
	void OnDishAssembled(ERestaurantItem Dish);

	// ---- IRestaurantInteractable ----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	void RefreshDisplays();
	void ShowItem(UStaticMeshComponent* Display, ERestaurantItem Item, const FVector& BaseLocation);

	TArray<ERestaurantItem> Contents;
	ERestaurantItem ReadyDish = ERestaurantItem::None;

	/** 顯示元件在藍圖裡擺的原位置（ShowItem 會加上 Offset） */
	TArray<FVector> DisplayBaseLocations;
	FVector DishBaseScale = FVector::OneVector;
	float PopTimeLeft = 0.f;

	// ---- 合成動畫 ----
	float CombineTime = -1.f; // < 0 = 沒在播
	TArray<ERestaurantItem> CombineItems;   // 湊齊的那幾樣（最多 3 樣顯示）
	TArray<FVector> CombineStart;           // 各自在檯面上的位置
	TArray<FVector> CombineOrbitStart;      // 飄起來後、開始轉圈的位置
	TArray<FVector> CombineBaseScale;
	TArray<FRotator> CombineBaseRotation;
	TArray<FVector> CombineEndOfOrbit;      // 轉完圈、開始縮進中間的位置
	TArray<FVector> CombinePrevPos;         // 上一格的位置（光點沿路補滿）
	TArray<FVector> TrailLast;              // 上一段光帶的終點
	float TrailAccum = 0.f;
	float RevealSparkleLeft = 0.f;
	float SparkAccum = 0.f;
	float AmbientAccum = 0.f;
	bool bDishRevealed = false;
	bool bRingBurst = false;

	struct FSpark
	{
		FVector Pos = FVector::ZeroVector;
		FVector Vel = FVector::ZeroVector;
		float Age = 0.f;
		float Life = -1.f; // < 0 = 沒在用
		float Size = 2.f;
		float Glow = 3.f;
		FVector Stretch = FVector::ZeroVector; // 不是 0 = 拉長成一條光（沿這個方向、這麼長）
	};
	TArray<FSpark> SparkState;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Sparks;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SparkMIDs;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Rays;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RayMIDs;
	TArray<FVector> RayDirs;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlashMID;

	FTimerHandle DemoTimer;
	void RunDemo();
	void CreateEffectPool();
	void StartCombine(const TArray<ERestaurantItem>& Items);
	void UpdateCombine(float DeltaSeconds);
	void SpawnSpark(const FVector& Pos, const FVector& Vel, float Life, float Size, float Glow, const FVector& Stretch = FVector::ZeroVector);
	void UpdateSparks(float DeltaSeconds);
	FVector CombineCenter() const;
	UStaticMeshComponent* SlotDisplay(int32 Index) const;
};
