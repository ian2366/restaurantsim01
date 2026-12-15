// 食材放置區的一格（ian，PLAN「食材放置區：廚房後牆左段，放置／拿取，一共 8 格，暫放物品」）。
// 物品欄滿了、或食材先拿出來備著的時候，把手上的東西暫時放在這裡。
//
// 怎麼用（玩家）：光線指著這一格按扳機（電腦模式按 E）
//   - 手上有東西、格子空的 → 放上去（物品欄那一格變空）
//   - 空手、格子上有東西   → 拿回手上
//   - 格子上已經有東西、手上也拿著東西 → 不能放（一格只放 1 個，跟物品欄一樣不能疊）
// 什麼都能放：食材、處理過的食材、做好的菜、咖啡、拖把。
//
// 怎麼放進場景（alex 主地圖）：一格一個 Actor，主地圖放 8 個，排在廚房後牆左段的檯面上。
//   Actor 的位置 = 格子的檯面（物品放在這個點上面）。HitBox 是光線點得到的範圍，大小可以在 Details 調。
//   物品模型用 neil 的 UNeilItemVisuals（rayyo 的模型），不用另外設定。
//   托盤：rayyo 的 /Game/Art/Kitchen/SM_Tray 上傳後自動套用（TrayMeshAsset），東西放在托盤上面。還沒有的話格子是隱形的。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/RestaurantInteractable.h"
#include "ItemStorageSlot.generated.h"

class UBoxComponent;
class UStaticMesh;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStorageSlotChanged, AItemStorageSlot*, Slot, ERestaurantItem, StoredItem);

UCLASS()
class RESTAURANTSIM01_API AItemStorageSlot : public AActor, public IRestaurantInteractable
{
	GENERATED_BODY()

public:
	AItemStorageSlot();

	// 格子上放的東西（空的是 None）
	UFUNCTION(BlueprintPure, Category = "Restaurant|StorageSlot")
	ERestaurantItem GetStoredItem() const { return StoredItem; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|StorageSlot")
	bool IsEmpty() const { return StoredItem == ERestaurantItem::None; }

	// 直接放一個東西上去（測試、關卡一開始先擺好食材用）。None = 清空。
	UFUNCTION(BlueprintCallable, Category = "Restaurant|StorageSlot")
	void SetStoredItem(ERestaurantItem Item);

	// 放上去、拿走時通知（音效、特效想接可以用）
	UPROPERTY(BlueprintAssignable, Category = "Restaurant|StorageSlot")
	FOnStorageSlotChanged OnStoredItemChanged;

	// 物品模型最長邊縮到幾公分（太大的東西，例如拖把，也會縮進格子裡）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|StorageSlot", meta = (ClampMin = "1"))
	float ItemMaxSize = 22.f;

	// 光線點得到的範圍（Visibility）。格子空的時候也點得到
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|StorageSlot")
	TObjectPtr<UBoxComponent> HitBox;

	// 托盤模型（沒有碰撞）。Actor 的位置 = 托盤底部
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|StorageSlot")
	TObjectPtr<UStaticMeshComponent> Tray;

	// 托盤用哪個模型。預設找 rayyo 的 SM_Tray，檔案還不存在就不顯示（不會報錯）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|StorageSlot")
	TSoftObjectPtr<UStaticMesh> TrayMeshAsset;

	// 放上去的東西的模型（沒有碰撞）
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|StorageSlot")
	TObjectPtr<UStaticMeshComponent> ItemDisplay;

	// 做好的菜下面的碗（菜的模型不含碗，跟上菜點、手上拿的一樣疊起來）。掛在 ItemDisplay 底下，跟菜一起縮放
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Restaurant|StorageSlot")
	TObjectPtr<UStaticMeshComponent> BowlDisplay;

	// 碗用哪個模型。預設 rayyo 的 SM_CleanBowl，檔案不存在就只放菜
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restaurant|StorageSlot")
	TSoftObjectPtr<UStaticMesh> BowlMeshAsset;

	// ---- IRestaurantInteractable ----
	virtual FText GetInteractionText_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual bool CanInteract_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) const override;
	virtual ERestaurantItem Interact_Implementation(APawn* InteractingPawn, ERestaurantItem HeldItem) override;

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

private:
	void ApplyTrayMesh();
	void UpdateDisplay();
	UStaticMesh* LoadBowlMesh() const;

	// 托盤頂面的高度（相對 Actor）；沒有托盤是 0
	float GetTrayTopZ() const;

	UPROPERTY(VisibleInstanceOnly, Category = "Restaurant|StorageSlot")
	ERestaurantItem StoredItem = ERestaurantItem::None;
};
