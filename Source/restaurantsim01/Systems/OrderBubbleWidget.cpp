#include "Systems/OrderBubbleWidget.h"

#include "Components/TextBlock.h"

void UOrderBubbleWidget::SetOrderText(const FText& OrderText)
{
	if (DishText)
	{
		DishText->SetText(OrderText);
	}
}
