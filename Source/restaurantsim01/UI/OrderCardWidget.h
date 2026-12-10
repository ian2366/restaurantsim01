// kuoyc：客人展開的完整點單（#9、#10、PLAN 5.4、6.2）。
//
// - 玩家凝視入座的客人約 1 秒，ian 的 ACustomer 會廣播 OnOrderExpanded(true)，UCustomerUIComponent 就顯示這張卡；
//   視線移開、客人開始吃、離開、被打倒時 OnOrderExpanded(false) → 收起。
// - 內容（每幀從 ACustomer 讀，不自己存遊戲狀態）：
//     「N 號桌」
//     [圖示] 菜名          等待中／已送達
//     [圖示] 咖啡          等待中／已送達（沒點咖啡就不顯示這一行）
//     耐心條（綠／黃／紅跟客人的燈號一樣）＋「剩 24 秒」
// - 圖示：FRestaurantUIStyle::FindItemIcon（rayyo 的 T_Icon_*），找不到就只顯示文字。
// - 版面全部用 C++ 在 WidgetTree 裡產生，卡片貼齊 Widget 的底部中央（UCustomerUIComponent 把 Pivot 設在底部）。
// - 展開時有一個小小的彈出動畫。
// - 效能：手動重繪。TickCard() 只有內容改變或動畫中才回傳 true。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Core/RestaurantTypes.h"
#include "OrderCardWidget.generated.h"

class ACustomer;
class UBorder;
class UCanvasPanel;
class UHorizontalBox;
class UImage;
class USizeBox;
class UTextBlock;

UCLASS()
class RESTAURANTSIM01_API UOrderCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 要顯示哪一位客人 */
	void SetCustomer(ACustomer* InCustomer);

	/** 展開時呼叫：重新讀一次內容、播彈出動畫 */
	void PlayOpen();

	/** 每幀呼叫（展開時）。回傳 true = 畫面有變，需要重繪 WidgetComponent */
	bool TickCard(float DeltaSeconds);

	/** Widget 的設計尺寸（像素）。卡片貼齊底部中央，上面是透明的 */
	static const FVector2D DesignSize;

	/** 彈出動畫的時間（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0.01"))
	float OpenDuration = 0.18f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	struct FRowWidgets
	{
		TObjectPtr<UHorizontalBox> Box;
		TObjectPtr<UImage> Icon;
		TObjectPtr<UTextBlock> Name;
		TObjectPtr<UTextBlock> Status;
	};

	void BuildWidgetTree();
	void BuildRow(class UVerticalBox* Parent, FRowWidgets& Row);
	void ApplyRow(FRowWidgets& Row, ERestaurantItem Item, bool bVisible, bool bDelivered);
	bool RefreshContent(bool bForce);
	void ApplyOpenScale();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Card;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> PatienceFillBox;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> PatienceFill;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PatienceText;

	// UPROPERTY 不能放在一般 struct 裡；這些 Widget 都在 WidgetTree 裡，由 WidgetTree 持有
	FRowWidgets DishRow;
	FRowWidgets CoffeeRow;

	TWeakObjectPtr<ACustomer> Customer;

	// 上一次畫的內容：沒變就不重繪
	int32 LastTable = -1;
	ERestaurantItem LastDish = ERestaurantItem::None;
	bool bLastWantsCoffee = false;
	bool bLastDishDelivered = false;
	bool bLastCoffeeDelivered = false;
	int32 LastSeconds = -1;
	float LastRatio = -1.f;
	uint8 LastMood = 255;

	float OpenRemaining = 0.f;
};
