// 砸食材的提示框（neil）：客人頭旁邊一個小框「按下扳機砸下去」，面向玩家。樣式用 kuoyc 的 FRestaurantUIStyle。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Actor.h"
#include "FoodThrowPrompt.generated.h"

class ACustomer;
class UTextBlock;
class UWidgetComponent;

UCLASS()
class RESTAURANTSIM01_API UFoodThrowPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 FontSize = 40;
	static const FVector2D DesignSize;

	void SetText(const FText& InText);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	FText PendingText;
};

UCLASS(NotBlueprintable)
class RESTAURANTSIM01_API AFoodThrowPrompt : public AActor
{
	GENERATED_BODY()

public:
	AFoodThrowPrompt();

	/** 顯示在客人頭旁邊（從玩家看過去的右邊），面向玩家。bSplash = 咖啡（「潑下去」） */
	void ShowFor(const ACustomer* Customer, const FVector& ViewerLoc, bool bVR, bool bSplash);
	void HideNow();
	bool IsShowing() const { return bShowing; }
	FText GetShownText() const { return ShownText; }

protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UWidgetComponent> Panel;

private:
	bool bShowing = false;
	FText ShownText;
};
