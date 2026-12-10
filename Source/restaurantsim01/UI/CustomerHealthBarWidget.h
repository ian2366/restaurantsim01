// kuoyc：客人頭上的血條（#9、#12、PLAN 第 8 節）。
//
// - UCustomerUIComponent 綁 ian 的 ACustomer::OnHealthChanged，第一次被打才顯示，呼叫 SetHealth()。
// - 外觀：深色底框 + 填色條（綠 → 黃 → 紅），扣血時白色「殘影」從舊的血量慢慢縮到新的血量，整條彈一下。
// - 客人被打倒（IsDead）後血條停在 0，跟著客人一起消失（ian 的 DeathDelay）。
// - 版面全部用 C++ 在 WidgetTree 裡產生。手動重繪：TickBar() 只有動畫中才回傳 true。

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CustomerHealthBarWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UCanvasPanelSlot;

UCLASS()
class RESTAURANTSIM01_API UCustomerHealthBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Ratio = 目前血量 / 最大血量（0～1）。bAnimate = 播扣血動畫 */
	void SetHealth(float Ratio, bool bAnimate);

	/** 每幀呼叫。回傳 true = 畫面有變，需要重繪 WidgetComponent */
	bool TickBar(float DeltaSeconds);

	float GetHealthRatio() const { return HealthRatio; }

	/** Widget 的設計尺寸（像素） */
	static const FVector2D DesignSize;

	/** 殘影開始縮之前停多久（秒） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0"))
	float TrailDelay = 0.25f;

	/** 殘影每秒縮多少（比例） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Restaurant|UI", meta = (ClampMin = "0.01"))
	float TrailSpeed = 1.2f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildWidgetTree();
	void ApplyState();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Frame;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Trail;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Fill;

	float HealthRatio = 1.f;
	float TrailRatio = 1.f;
	float TrailHold = 0.f;
	float HitRemaining = 0.f;
	bool bNeedsRedraw = true;
};
