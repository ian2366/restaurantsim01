// 物品外觀查詢（neil 維護）：ERestaurantItem → rayyo 做的 3D 模型（Content/Art/Props）。
//
// 找模型的規則（照 rayyo 的命名）：
//   /Game/Art/Props/SM_Ing_<物品>  →  /Game/Art/Props/SM_<物品>
//   例外：Coffee → SM_CoffeeCup、CleaningTool → SM_Mop
// rayyo 換模型時只要保持檔名，這邊不用改。

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/RestaurantTypes.h"
#include "NeilItemVisuals.generated.h"

class APawn;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class RESTAURANTSIM01_API UNeilItemVisuals : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 物品的 3D 模型；找不到回傳 nullptr */
	UFUNCTION(BlueprintPure, Category = "Restaurant|Visuals")
	static UStaticMesh* GetItemMesh(ERestaurantItem Item);

	/** 把元件換成物品的模型，並等比縮放到最長邊 = MaxSize 公分。找不到模型就隱藏，回傳 false */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Visuals")
	static bool ApplyItemMesh(UStaticMeshComponent* Component, ERestaurantItem Item, float MaxSize);

	/** 模型縮放到最長邊 = MaxSize 時要用的等比縮放值 */
	static float GetFitScale(const UStaticMesh* Mesh, float MaxSize);

	/** 讓玩家的手把震一下（VR 兩隻手把＋電腦模式的搖桿）。Strength 0~1 */
	static void Rumble(APawn* Pawn, float Strength, float Duration);

	/** 在某個位置播音效，音高和音量每次隨機差一點，重複聽才不會膩。Sound 是空的就不播 */
	static void PlaySound(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float PitchJitter = 0.08f);
};
