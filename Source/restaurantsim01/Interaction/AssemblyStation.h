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

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "AssemblyStation.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;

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
};
