// kuoyc：每位客人身上的 UI（完整點單、血條）。#9、#12、PLAN 5.4、6.2、第 8 節。
//
// - 不改 ian 的 ACustomer / BP_Customer：UCustomerUISubsystem 在客人生成時，於執行時把這個元件加到客人身上，
//   這個元件再自己建立兩個 UWidgetComponent（掛在客人的根元件上）。
// - 完整點單：綁 ACustomer::OnOrderExpanded。展開時顯示 UOrderCardWidget，收起時藏起來。
//   不做深度測試（M_HUDWidget_NoDepth），不會被桌子、其他客人擋住。
// - 血條：綁 ACustomer::OnHealthChanged，第一次被打才顯示（UCustomerHealthBarWidget）。
//   被打倒後停在 0，跟著客人一起消失（ian 的 DeathDelay）。血條會被牆擋住（正常的深度測試）。
// - 位置：從玩家看過去，放在客人的「右側」、差不多眼睛的高度（點單在上、血條在下）。
//   不放頭上：ian 的點餐氣泡在頭上 Z 140、寬 100 cm，再往上放站著的玩家要抬頭才看得到；
//   也不放正中間：凝視進度圈在客人身上。每幀依玩家位置重新計算，玩家走到哪都在右側。
// - 玩家站得遠時點單和血條會等比例放大（ReadableDistance），HTC Vive 這種解析度較低的頭盔也看得清楚。
// - 兩個 Widget 都永遠面向玩家的相機、沒有碰撞（不會擋住凝視射線）、手動重繪、暫停中也會更新。

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CustomerUIComponent.generated.h"

class ACustomer;
class UCameraComponent;
class UCustomerHealthBarWidget;
class UOrderCardWidget;
class UWidgetComponent;

UCLASS(ClassGroup = (Restaurant), meta = (BlueprintSpawnableComponent))
class RESTAURANTSIM01_API UCustomerUIComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCustomerUIComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * 完整點單底部中央的位置（cm），從客人根元件（膠囊中心）算起，方向以玩家的視角為準：
	 * X = 朝玩家、Y = 玩家看過去的右邊、Z = 上方
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|CustomerUI")
	FVector OrderCardOffset = FVector(10.f, 62.f, 22.f);

	/** 完整點單在世界中的寬度（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|CustomerUI", meta = (ClampMin = "1"))
	float OrderCardWorldWidth = 36.f;

	/** 血條中心的位置（cm），方向跟 OrderCardOffset 一樣以玩家的視角為準。預設在點單的正下方 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|CustomerUI")
	FVector HealthBarOffset = FVector(10.f, 62.f, 15.f);

	/** 血條在世界中的寬度（cm，量到外框） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|CustomerUI", meta = (ClampMin = "1"))
	float HealthBarWorldWidth = 26.f;

	/**
	 * 隨距離放大（VR 看得清楚）：玩家離客人比這個距離（cm）遠時，點單和血條等比例放大，
	 * 讓字在眼睛裡的大小跟在這個距離時一樣。以 HTC Vive 初代（每度約 10 像素）為準：
	 * 1.2 公尺時點單最小的字約 1.2°，中文看得清楚。
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|CustomerUI", meta = (ClampMin = "10"))
	float ReadableDistance = 120.f;

	/** 隨距離放大的上限（倍） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|CustomerUI", meta = (ClampMin = "1"))
	float MaxDistanceScale = 2.5f;

	UFUNCTION(BlueprintPure, Category = "Restaurant|CustomerUI")
	bool IsOrderCardVisible() const { return bOrderShown; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|CustomerUI")
	bool IsHealthBarVisible() const { return bHealthShown; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|CustomerUI")
	UWidgetComponent* GetOrderCardPanel() const { return OrderCardPanel; }

	UFUNCTION(BlueprintPure, Category = "Restaurant|CustomerUI")
	UWidgetComponent* GetHealthBarPanel() const { return HealthBarPanel; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UWidgetComponent* CreatePanel(const TCHAR* Name, TSubclassOf<class UUserWidget> WidgetClass, const FVector2D& DrawSize,
		const FVector2D& Pivot, float WorldWidth, bool bNoDepth);
	void UpdatePlacement();
	void PlacePanel(UWidgetComponent* Panel, const FVector& Offset, float WorldWidth, float DistanceScale, const FVector& ViewLocation) const;
	UOrderCardWidget* GetOrderCard() const;
	UCustomerHealthBarWidget* GetHealthBar() const;

	UFUNCTION()
	void HandleOrderExpanded(ACustomer* InCustomer, bool bExpanded);

	UFUNCTION()
	void HandleHealthChanged(ACustomer* InCustomer, float Health, float MaxHealth);

	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> OrderCardPanel;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> HealthBarPanel;

	TWeakObjectPtr<ACustomer> Customer;
	TWeakObjectPtr<UCameraComponent> PlayerCamera;
	bool bOrderShown = false;
	bool bHealthShown = false;
};
