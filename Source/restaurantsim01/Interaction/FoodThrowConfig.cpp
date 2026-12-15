#include "Interaction/FoodThrowConfig.h"

namespace
{
	FFoodThrowStyle MakeStyle(float FlightTime, float ArcHeight, const FRotator& Spin, const FLinearColor& Color, int32 Count,
		EFoodSplatKind Kind, bool bBounce, float Rumble)
	{
		FFoodThrowStyle S;
		S.FlightTime = FlightTime;
		S.ArcHeight = ArcHeight;
		S.SpinPerSecond = Spin;
		S.BurstColor = Color;
		S.BurstCount = Count;
		S.SplatKind = Kind;
		S.bBounceOff = bBounce;
		S.RumbleStrength = Rumble;
		return S;
	}
}

UFoodThrowConfig::UFoodThrowConfig()
{
	using E = ERestaurantItem;
	Styles.Add(E::Egg, MakeStyle(0.35f, 40.f, FRotator(360.f, 540.f, 0.f), FLinearColor(1.f, 0.82f, 0.15f), 14, EFoodSplatKind::EggFace, false, 0.3f));
	Styles.Add(E::Rice, MakeStyle(0.3f, 15.f, FRotator(0.f, 180.f, 0.f), FLinearColor(1.f, 1.f, 0.94f), 24, EFoodSplatKind::RiceCoat, false, 0.3f));
	Styles.Add(E::Meat, MakeStyle(0.5f, 70.f, FRotator(200.f, 0.f, 120.f), FLinearColor(0.9f, 0.25f, 0.25f), 10, EFoodSplatKind::Handprint, true, 1.f));
	Styles.Add(E::Sauce, MakeStyle(0.4f, 35.f, FRotator(540.f, 0.f, 300.f), FLinearColor(0.35f, 0.17f, 0.06f), 16, EFoodSplatKind::SauceDrip, false, 0.3f));

	PromptVR = FText::FromString(TEXT("按下扳機砸下去"));
	PromptDesktop = FText::FromString(TEXT("按 E 砸下去"));
	SplatMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Environment/Materials/M_Neil_FoodSplat.M_Neil_FoodSplat")));
	BurstMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Environment/Materials/M_Neil_FoodBurst.M_Neil_FoodBurst")));
}

const UFoodThrowConfig* UFoodThrowConfig::Get()
{
	// 每幀都會呼叫：已載入就直接找到；還沒載入只試著從磁碟載一次
	static const TCHAR* Path = TEXT("/Game/Interaction/DA_FoodThrow.DA_FoodThrow");
	if (const UFoodThrowConfig* Loaded = FindObject<UFoodThrowConfig>(nullptr, Path))
	{
		return Loaded;
	}
	static bool bTriedDisk = false;
	if (!bTriedDisk)
	{
		bTriedDisk = true;
		if (const UFoodThrowConfig* Asset = LoadObject<UFoodThrowConfig>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Asset;
		}
	}
	return GetDefault<UFoodThrowConfig>();
}
