// kuoyc：右手光線的互動提示（TEAM.md：URestaurantPointerComponent 的 OnHoverChanged → 互動提示 UI）。
// 由 ARestaurantPointerHintActor 的 WidgetComponent 顯示在光線指到的地方。
//
//   可以互動：［扳機］放入蛋       ← 黃色小標 + 白字
//   不能互動但有說明：要拿打掃用具才能清   ← 黃字、沒有扳機標
//
// 文字來自各物件自己的 GetInteractionText（neil、ian 的程式），這裡只負責顯示。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PointerHintWidget.generated.h"

class UBorder;
class UTextBlock;

UCLASS()
class RESTAURANTSIM01_API UPointerHintWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 設定提示。回傳 true = 內容有變，需要重繪 */
	bool SetHint(const FText& Text, bool bCanInteract);

	static const FVector2D DesignSize;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Badge;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	FText CurrentText;
	bool bCurrentCanInteract = false;
	bool bHasHint = false;
};
