// 客人頭上氣泡的 C++ 父類別（ian）。排版在藍圖 WBP_OrderBubble 裡做，邏輯在這裡。
// 使用方式：
//   1. WBP_OrderBubble 的父類別（Class Settings → Parent Class）選 OrderBubbleWidget
//   2. WBP 裡一定要有一個 Text 元件，名稱叫 DishText（名字要完全一樣）
//   3. BP_Customer 的 OrderBubble 元件，Widget Class 選 WBP_OrderBubble
// 之後 ACustomer 點餐時會自動呼叫 SetOrderText，不用在藍圖接線。
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "OrderBubbleWidget.generated.h"

class UTextBlock;

UCLASS(Abstract)
class RESTAURANTSIM01_API UOrderBubbleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// 設定氣泡上的文字，例如「蛋炒飯 + 咖啡」
	UFUNCTION(BlueprintCallable, Category = "Restaurant|UI")
	void SetOrderText(const FText& OrderText);

protected:
	// BindWidget：WBP 裡名稱叫 DishText 的 Text 元件會自動接到這裡。沒有的話 WBP 會編譯失敗並提示。
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UTextBlock> DishText;
};
