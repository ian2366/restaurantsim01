// kuoyc：牆上的配方圖（#33 B）。畫面內容見 URecipeBoardWidget。
//
// 擺放：
// - 地圖裡有放這個 Actor 的話就用地圖裡的（alex 想調位置時，在主地圖放一個 RestaurantRecipeBoardActor 就好）。
// - 沒放的話，URestaurantHUDSubsystem 在 L_Restaurant 開始時自動生成一個，放在廚房後牆、置物架上方
//   （GetDefaultTransform）：站在櫃台轉身拿冰箱、咖啡時就看得到，約 2.7 公尺。不會存進地圖。
//   左牆的菜單板離櫃台約 11 公尺，VR 裡看不清楚，所以沒有放在那裡。
// - 跟牆一起被遮擋（一般的 Widget 材質，不是永遠畫在最上面），沒有碰撞，不會擋到凝視和右手光線。

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RecipeBoardActor.generated.h"

class UWidgetComponent;

UCLASS()
class RESTAURANTSIM01_API ARestaurantRecipeBoardActor : public AActor
{
	GENERATED_BODY()

public:
	ARestaurantRecipeBoardActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** 配方圖在牆上的寬度（cm）。高度照比例（160 → 90 cm） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|RecipeBoard", meta = (ClampMin = "20"))
	float BoardWorldWidth = 160.f;

	/** 沒有放在地圖裡時，自動生成的位置：L_Restaurant 廚房後牆（y 987）置物架上方，正面朝櫃台（-Y） */
	static FTransform GetDefaultTransform();

	/** 自動生成只在這張地圖（其他測試地圖要的話自己放一個） */
	static const TCHAR* DefaultMapName;

protected:
	virtual void BeginPlay() override;

private:
	void ApplyScale();

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|RecipeBoard")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Restaurant|RecipeBoard")
	TObjectPtr<UWidgetComponent> Board;

	/** 開始後幾秒內定期重畫：圖示貼圖是串流載入的，第一次畫的時候可能還是模糊的低解析度 */
	float RedrawTimeLeft = 0.f;
	float RedrawAccumulator = 0.f;
};
