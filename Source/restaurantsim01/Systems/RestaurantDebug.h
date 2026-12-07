// 測試用訊息（ian）：同時印在遊戲畫面左上角和 Output Log（前面會加 [Restaurant]）。
// 不想看畫面上的訊息：遊戲中按 ~ 開主控台，輸入 restaurant.Debug 0（Output Log 還是會記錄）。
// 畫面上的文字用英文，因為除錯字型不一定有中文字。
#pragma once

#include "CoreMinimal.h"

namespace RestaurantDebug
{
	RESTAURANTSIM01_API void Print(const FString& Message, const FColor& Color = FColor::Cyan);
}
