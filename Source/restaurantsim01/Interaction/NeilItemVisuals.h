// 物品外觀查詢（neil 維護）：ERestaurantItem → rayyo 做的 3D 模型（Content/Art/Props）。
//
// 找模型的規則（照 rayyo 的命名）：
//   /Game/Art/Props/SM_Ing_<物品>  →  /Game/Art/Props/SM_<物品>
//   例外：Coffee → SM_CoffeeCup、CleaningTool → SM_Mop
//         WashedVegetable → 菜的模型（rayyo 洗過的菜上的水珠看起來像蟲），改疊一層鮮豔有光澤的材質（CreateItemOverlay）
// rayyo 換模型時只要保持檔名，這邊不用改。

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/RestaurantTypes.h"
#include "NeilItemVisuals.generated.h"

class APawn;
class USoundBase;
class UMaterialInterface;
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

	/** 物品要疊在模型上的材質（Overlay）；洗過的菜 = 更鮮豔、有光澤。不需要的物品回傳 nullptr。
	 *  用 M_Neil_WashOverlay（Content/Environment/Materials），Outer 是材質實例的擁有者（通常是元件） */
	static UMaterialInterface* CreateItemOverlay(ERestaurantItem Item, UObject* Outer);

	/** 把元件換成物品的模型，並等比縮放到最長邊 = MaxSize 公分，順便套上物品的 Overlay（沒有就清掉）。找不到模型就隱藏，回傳 false */
	UFUNCTION(BlueprintCallable, Category = "Restaurant|Visuals")
	static bool ApplyItemMesh(UStaticMeshComponent* Component, ERestaurantItem Item, float MaxSize);

	/** 模型縮放到最長邊 = MaxSize 時要用的等比縮放值 */
	static float GetFitScale(const UStaticMesh* Mesh, float MaxSize);

	/** 讓玩家的手把震一下（VR 兩隻手把＋電腦模式的搖桿）。Strength 0~1 */
	static void Rumble(APawn* Pawn, float Strength, float Duration);

	/** 在某個位置播音效，音高和音量每次隨機差一點，重複聽才不會膩。Sound 是空的就不播 */
	static void PlaySound(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float PitchJitter = 0.08f);
};
