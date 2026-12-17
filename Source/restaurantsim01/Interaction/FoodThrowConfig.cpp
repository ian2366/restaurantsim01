#include "Interaction/FoodThrowConfig.h"

#include "Sound/SoundBase.h"

namespace
{
	FFoodThrowStyle MakeStyle(float FlightTime, const FRotator& Spin, const FLinearColor& Color, int32 Count,
		EFoodSplatKind Kind, bool bBounce, float Rumble)
	{
		FFoodThrowStyle S;
		S.FlightTime = FlightTime;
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
	Styles.Add(E::Egg, MakeStyle(0.35f, FRotator(360.f, 540.f, 0.f), FLinearColor(1.f, 0.82f, 0.15f), 14, EFoodSplatKind::EggFace, false, 0.3f));
	Styles.Add(E::Rice, MakeStyle(0.3f, FRotator(0.f, 180.f, 0.f), FLinearColor(1.f, 1.f, 0.94f), 24, EFoodSplatKind::RiceCoat, false, 0.3f));
	Styles.Add(E::Meat, MakeStyle(0.5f, FRotator(200.f, 0.f, 120.f), FLinearColor(0.9f, 0.25f, 0.25f), 10, EFoodSplatKind::Handprint, true, 1.f));
	Styles.Add(E::Sauce, MakeStyle(0.4f, FRotator(540.f, 0.f, 300.f), FLinearColor(0.35f, 0.17f, 0.06f), 16, EFoodSplatKind::SauceDrip, false, 0.3f));
	FFoodThrowStyle Coffee = MakeStyle(0.3f, FRotator::ZeroRotator, FLinearColor(0.32f, 0.17f, 0.07f), 20, EFoodSplatKind::CoffeeSplash, false, 0.3f);
	Coffee.bSplash = true;
	Styles.Add(E::Coffee, Coffee);

	// 蛋：無限丟（只受冷卻限制）、每顆扣 1 血、不減耐心，臉旁邊跳一串紅色的 -1，每顆隨機一個迷因音效
	{
		FFoodThrowHitRule Egg;
		Egg.bUnlimited = true;
		Egg.Damage = 1.f;
		Egg.bScalesPatience = false;
		Egg.Cooldown = 0.1f;
		Egg.PopText = TEXT("-1");
		Egg.PopColor = FColor(120, 0, 0); // 純紅偏暗：亮光下帶綠藍會變粉紅，太亮會被色調轉換推成橘色
		Egg.PopScatter = 14.f;
		// Freesound 上 CC0 的音效（不用標出處），剪短、音量對齊後匯入
		for (const TCHAR* Name : { TEXT("bruh"), TEXT("bonk"), TEXT("bonkclick"), TEXT("boing"), TEXT("splat"), TEXT("boom") })
		{
			Egg.MemeSounds.Add(TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Interaction/Audio/SFX_EggMeme_%s.SFX_EggMeme_%s"), Name, Name))));
		}
		HitRules.Add(E::Egg, Egg);
	}

	PromptVR = FText::FromString(TEXT("按左扳機砸下去"));
	PromptDesktop = FText::FromString(TEXT("按 F 砸下去"));
	PromptSplashVR = FText::FromString(TEXT("按左扳機潑下去"));
	PromptSplashDesktop = FText::FromString(TEXT("按 F 潑下去"));
	SplatMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Environment/Materials/M_Neil_FoodSplat.M_Neil_FoodSplat")));
	SplatShellMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Interaction/M_Neil_FoodSplatShell.M_Neil_FoodSplatShell")));
	BurstMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Environment/Materials/M_Neil_FoodBurst.M_Neil_FoodBurst")));
}

const FFoodThrowStyle* UFoodThrowConfig::FindStyle(ERestaurantItem Item) const
{
	if (const FFoodThrowStyle* Own = Styles.Find(Item))
	{
		return Own;
	}
	const UFoodThrowConfig* Defaults = GetDefault<UFoodThrowConfig>();
	return Defaults != this ? Defaults->Styles.Find(Item) : nullptr;
}

FFoodThrowHitRule UFoodThrowConfig::GetHitRule(ERestaurantItem Item) const
{
	if (const FFoodThrowHitRule* Own = HitRules.Find(Item))
	{
		return *Own;
	}
	if (const UFoodThrowConfig* Defaults = GetDefault<UFoodThrowConfig>(); Defaults != this)
	{
		if (const FFoodThrowHitRule* Default = Defaults->HitRules.Find(Item))
		{
			return *Default;
		}
	}
	FFoodThrowHitRule Rule;
	Rule.Damage = HitDamage;
	Rule.bScalesPatience = PatienceScale < 1.f;
	Rule.Cooldown = Cooldown;
	return Rule;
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
