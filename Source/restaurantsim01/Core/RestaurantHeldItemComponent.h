// 手上看得到物品（組長維護，PLAN 4.5、#31）。
//
// 物品欄選到哪一格，右手就拿著那一格東西的模型；空格就空手。只是看得到，玩法不變（還是光線＋扳機交付）。
// 全部掛右手：食材、咖啡、拖把、做好的菜。左手留給 kuoyc 的配方卡。
// - 做好的菜：rayyo 的菜模型不含碗，下面另外放 SM_CleanBowl（跟上菜點 AServingSpot 一樣，#31）
// - 拖把：拿著拖把清血漬時，neil 的拖地動畫（ABloodStain::IsMopping）會另外生一支拖把，這段時間手上的先藏起來（#31）
//
// - VR：掛在右手的 MotionControllerRightGrip 底下
// - 電腦測試模式（沒有頭盔）：掛在相機右下方，像第一人稱遊戲拿在手上
// - 模型用 neil 的 UNeilItemVisuals::ApplyItemMesh（rayyo 的 /Game/Art/Props），模型中心對準手
//
// 從冰箱等拿東西時，東西會先飛進物品欄：飛到了手上才出現，跟物品欄的畫面同步（#31，kuoyc 的 GetDisplayedItemAt）。
//
// 戴著頭盔調 VR 的位置（不用重新編譯）：在電腦按 ~ 開主控台
//   restaurant.HandOffset 6 0 -2      （cm，前 右 上）
//   restaurant.HandRotation 0 0 0     （度，Pitch Yaw Roll）
// 不加數字會印出現在的值。調好把數字告訴 alex，改成下面的預設值。
//
// URestaurantPlayerInputComponent 會自動加這個元件，藍圖不用改。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/RestaurantTypes.h"
#include "RestaurantHeldItemComponent.generated.h"

class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class URestaurantInventoryComponent;

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API URestaurantHeldItemComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URestaurantHeldItemComponent();

	/** 右手要掛在哪個元件底下（BP_RestaurantPawn 的元件名稱） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	FName RightHandComponentName = TEXT("MotionControllerRightGrip");

	/** VR：模型相對右手握把的位置（cm，X 往前、Y 往右、Z 往上）和角度 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	FVector HandOffset = FVector(6.f, 0.f, -2.f);

	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	FRotator HandRotation = FRotator::ZeroRotator;

	/** 電腦測試模式：模型相對相機的位置（右下方），不擋到畫面中央的準心 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	FVector DesktopOffset = FVector(50.f, 22.f, -13.f);

	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	FRotator DesktopRotation = FRotator(0.f, -20.f, 0.f);

	/** 食材、咖啡縮放到最長邊幾公分 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem", meta = (ClampMin = "1"))
	float IngredientSize = 12.f;

	/** 做好的菜（碗）最長邊幾公分 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem", meta = (ClampMin = "1"))
	float DishSize = 18.f;

	/** 拖把最長邊幾公分（VR 裡太長會一直插進櫃台，所以比實際短） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem", meta = (ClampMin = "1"))
	float CleaningToolSize = 70.f;

	/** 做好的菜下面放的碗（菜和碗一起縮放到 DishSize） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	TSoftObjectPtr<UStaticMesh> BowlMeshAsset;

	/** 個別物品要另外轉的角度（加在 HandRotation／DesktopRotation 上）。預設拖把往前傾 25 度 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	TMap<ERestaurantItem, FRotator> RotationOverrides;

	/** 個別物品要另外調大小時填這裡（最長邊公分，會蓋過上面的預設） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	TMap<ERestaurantItem, float> SizeOverrides;

	/** 電腦測試模式要另外調大小的物品（最長邊公分）。預設拖把縮短，不擋右半邊畫面 */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	TMap<ERestaurantItem, float> DesktopSizeOverrides;

	/** 電腦測試模式要另外移位置的物品（加在 DesktopOffset 上） */
	UPROPERTY(EditAnywhere, Category = "Restaurant|HeldItem")
	TMap<ERestaurantItem, FVector> DesktopOffsetOverrides;

	/** VR：馬上換成新的位置和角度（主控台指令用） */
	void SetHandTransform(const FVector& Offset, const FRotator& Rotation);

	/** 選到的東西還在飛進物品欄，手上先不顯示 */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HeldItem")
	bool IsWaitingForFlyIn() const { return bWaitingForFlyIn; }

	/** 目前手上顯示的物品（None = 空手） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HeldItem")
	ERestaurantItem GetDisplayedItem() const { return DisplayedItem; }

	/** 手上的模型元件（還沒建立時是 nullptr） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HeldItem")
	UStaticMeshComponent* GetHeldMesh() const { return HeldMesh; }

	/** 菜下面的碗（還沒建立時是 nullptr；不是菜時看不到） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HeldItem")
	UStaticMeshComponent* GetHeldBowl() const { return HeldBowl; }

	/** 拖地動畫播放中，手上的拖把先藏起來（每次 Tick 會依 ABloodStain::IsMopping 自動設定，測試也可以直接呼叫） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|HeldItem")
	void SetHiddenWhileMopping(bool bHidden);

	UFUNCTION(BlueprintPure, Category = "Restaurant|HeldItem")
	bool IsHiddenWhileMopping() const { return bHiddenWhileMopping; }

	/** 物品要縮放到最長邊幾公分（食材／菜／拖把，或 SizeOverrides） */
	UFUNCTION(BlueprintPure, Category = "Restaurant|HeldItem")
	float GetSizeForItem(ERestaurantItem Item) const;

	/** 依物品欄目前選的格子重新顯示（物品欄變動時會自動呼叫） */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|HeldItem")
	void Refresh();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleInventoryChanged();

	UFUNCTION()
	void HandleSelectedSlotChanged(int32 SelectedSlot);

	/** 掛到右手（VR）或相機（電腦測試模式）；換了回傳 true */
	bool UpdateAttachment();
	USceneComponent* FindRightHand() const;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HeldMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HeldBowl;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> BowlMesh;

	UPROPERTY(Transient)
	TObjectPtr<URestaurantInventoryComponent> Inventory;

	/** 世界上有沒有血漬正在播拖地動畫 */
	bool IsAnyStainMopping() const;
	void UpdateVisibility();
	void UpdateTickInterval();
	void ForceRefresh();
	bool bHiddenWhileMopping = false;

	TWeakObjectPtr<USceneComponent> AttachedParent;
	bool bAttachedToHand = false;
	bool bWaitingForFlyIn = false;
	ERestaurantItem DisplayedItem = ERestaurantItem::None;
};
