// 砸食材的可調數值（neil）。編輯器裡改 Content/Interaction/DA_FoodThrow；沒有那個資源時用這裡的預設值。

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/RestaurantTypes.h"
#include "FoodThrowConfig.generated.h"

class UMaterialInterface;
class USoundBase;

/** 砸中後留在客人臉上的痕跡 */
UENUM(BlueprintType)
enum class EFoodSplatKind : uint8
{
	EggFace,    // 蛋黃加蛋白
	RiceCoat,   // 一層飯粒
	Handprint,  // 紅色巴掌印（肉）
	SauceDrip,  // 醬汁從頭頂往下流
};

USTRUCT(BlueprintType)
struct FFoodThrowStyle
{
	GENERATED_BODY()

	/** 飛到臉上要幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.05"))
	float FlightTime = 0.35f;

	/** 弧線最高點比直線高幾公分 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float ArcHeight = 40.f;

	/** 飛行中每秒轉多少 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FRotator SpinPerSecond = FRotator(360.f, 540.f, 0.f);

	/** 砸中噴出的粒子顏色、顆數 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FLinearColor BurstColor = FLinearColor(1.f, 0.85f, 0.2f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 BurstCount = 14;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EFoodSplatKind SplatKind = EFoodSplatKind::EggFace;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<USoundBase> HitSound;

	/** 砸中後食材往回彈、掉到地上（肉） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bBounceOff = false;

	/** 右手把震動強度（0 = 不震） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "1"))
	float RumbleStrength = 0.3f;
};

UCLASS(BlueprintType)
class RESTAURANTSIM01_API UFoodThrowConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	UFoodThrowConfig();

	/** 能丟的食材和它們的樣子（只有蛋、飯、肉、醬） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow")
	TMap<ERestaurantItem, FFoodThrowStyle> Styles;

	/** 兩次丟之間隔幾秒 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow", meta = (ClampMin = "0"))
	float Cooldown = 0.3f;

	/** 痕跡留幾秒、最後幾秒淡出、每個客人最多幾個 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Splat", meta = (ClampMin = "0.1"))
	float SplatLife = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Splat", meta = (ClampMin = "0"))
	float SplatFadeTime = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Splat", meta = (ClampMin = "1"))
	int32 MaxSplats = 3;

	/** 合成台正前方不能砸：正面往外幾公分、左右各比台面寬幾公分 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Assembly", meta = (ClampMin = "0"))
	float AssemblyFrontDepth = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Assembly", meta = (ClampMin = "0"))
	float AssemblySideMargin = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Prompt")
	FText PromptVR;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Prompt")
	FText PromptDesktop;

	/** 痕跡材質（參數 Color、Opacity）、粒子材質（參數 Color、Glow） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Look")
	TSoftObjectPtr<UMaterialInterface> SplatMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Look")
	TSoftObjectPtr<UMaterialInterface> BurstMaterial;

	/** 測試用：> 0 時每隔幾秒自動對最近的客人丟一樣食材（蛋、飯、肉、醬輪流），不用玩家、不扣物品。平常保持 0 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FoodThrow|Debug", meta = (ClampMin = "0"))
	float DemoInterval = 0.f;

	const FFoodThrowStyle* FindStyle(ERestaurantItem Item) const { return Styles.Find(Item); }

	/** DA_FoodThrow；沒有就用 C++ 預設值 */
	static const UFoodThrowConfig* Get();
};
