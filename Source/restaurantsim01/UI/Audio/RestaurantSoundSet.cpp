#include "UI/Audio/RestaurantSoundSet.h"

#include "Sound/SoundBase.h"

const TCHAR* URestaurantSoundSet::AssetPath = TEXT("/Game/UI/Audio/DA_RestaurantSounds.DA_RestaurantSounds");

namespace RestaurantSoundSet
{
	struct FDefaults
	{
		float Volume;
		float PitchJitter;
		float MinInterval;
	};

	FDefaults GetDefaults(ERestaurantSoundCue Cue)
	{
		switch (Cue)
		{
		case ERestaurantSoundCue::PointerHover: return { 0.35f, 0.04f, 0.08f };
		case ERestaurantSoundCue::SlotSelect:   return { 0.5f, 0.03f, 0.05f };
		case ERestaurantSoundCue::PunchHit:     return { 1.f, 0.1f, 0.05f };
		case ERestaurantSoundCue::DoorBell:     return { 0.8f, 0.f, 0.5f };
		case ERestaurantSoundCue::CustomerOrder:
		case ERestaurantSoundCue::CustomerImpatient:
		case ERestaurantSoundCue::CustomerAngryLeave:
		case ERestaurantSoundCue::CustomerThanks:
		case ERestaurantSoundCue::CustomerWrongItem:
		case ERestaurantSoundCue::CustomerKnockedOut:
			return { 1.f, 0.02f, 0.4f }; // 客人音高另外依每位客人固定偏移（CustomerPitchVariation）
		case ERestaurantSoundCue::CustomerHurt: return { 1.f, 0.04f, 0.15f };
		case ERestaurantSoundCue::Music:
		case ERestaurantSoundCue::Ambience:
		case ERestaurantSoundCue::LevelStart:
		case ERestaurantSoundCue::ClosingBell:
		case ERestaurantSoundCue::LevelCleared:
		case ERestaurantSoundCue::LevelFailed:
		case ERestaurantSoundCue::EndingVillain:
		case ERestaurantSoundCue::EndingPolice:
		case ERestaurantSoundCue::EndingLegend:
			return { 1.f, 0.f, 0.5f };
		default:
			return { 1.f, 0.05f, 0.05f };
		}
	}
}

URestaurantSoundSet::URestaurantSoundSet()
{
	for (uint8 Index = 0; Index < static_cast<uint8>(ERestaurantSoundCue::Count); ++Index)
	{
		const ERestaurantSoundCue Cue = static_cast<ERestaurantSoundCue>(Index);
		Cues.Add(Cue, MakeDefaultEntry(Cue));
	}
}

void URestaurantSoundSet::PostLoad()
{
	Super::PostLoad();
	for (uint8 Index = 0; Index < static_cast<uint8>(ERestaurantSoundCue::Count); ++Index)
	{
		const ERestaurantSoundCue Cue = static_cast<ERestaurantSoundCue>(Index);
		if (!Cues.Contains(Cue))
		{
			Cues.Add(Cue, MakeDefaultEntry(Cue));
		}
	}
}

FRestaurantSoundEntry URestaurantSoundSet::MakeDefaultEntry(ERestaurantSoundCue Cue)
{
	const RestaurantSoundSet::FDefaults Defaults = RestaurantSoundSet::GetDefaults(Cue);
	FRestaurantSoundEntry Entry;
	Entry.Variations.Add(TSoftObjectPtr<USoundBase>(GetDefaultSoundPath(Cue)));
	Entry.Volume = Defaults.Volume;
	Entry.PitchJitter = Defaults.PitchJitter;
	Entry.MinInterval = Defaults.MinInterval;
	return Entry;
}

float URestaurantSoundSet::GetCategoryVolume(ERestaurantSoundCategory Category) const
{
	switch (Category)
	{
	case ERestaurantSoundCategory::Voice: return VoiceVolume;
	case ERestaurantSoundCategory::Sfx:   return SfxVolume;
	case ERestaurantSoundCategory::UI:    return UIVolume;
	case ERestaurantSoundCategory::Music: return MusicVolume;
	default:                              return 1.f;
	}
}

ERestaurantSoundCategory URestaurantSoundSet::GetCategory(ERestaurantSoundCue Cue)
{
	switch (Cue)
	{
	case ERestaurantSoundCue::CustomerOrder:
	case ERestaurantSoundCue::CustomerImpatient:
	case ERestaurantSoundCue::CustomerAngryLeave:
	case ERestaurantSoundCue::CustomerThanks:
	case ERestaurantSoundCue::CustomerWrongItem:
	case ERestaurantSoundCue::CustomerHurt:
	case ERestaurantSoundCue::CustomerKnockedOut:
		return ERestaurantSoundCategory::Voice;
	case ERestaurantSoundCue::DoorBell:
	case ERestaurantSoundCue::PunchHit:
		return ERestaurantSoundCategory::Sfx;
	case ERestaurantSoundCue::Music:
	case ERestaurantSoundCue::Ambience:
		return ERestaurantSoundCategory::Music;
	default:
		return ERestaurantSoundCategory::UI;
	}
}

FSoftObjectPath URestaurantSoundSet::GetDefaultSoundPath(ERestaurantSoundCue Cue)
{
	const TCHAR* Prefix = TEXT("UI");
	switch (GetCategory(Cue))
	{
	case ERestaurantSoundCategory::Voice: Prefix = TEXT("VO"); break;
	case ERestaurantSoundCategory::Sfx:   Prefix = TEXT("SFX"); break;
	case ERestaurantSoundCategory::Music: Prefix = TEXT("MUS"); break;
	default: break;
	}
	const FString CueName = StaticEnum<ERestaurantSoundCue>()->GetNameStringByValue(static_cast<int64>(Cue));
	const FString AssetName = FString::Printf(TEXT("%s_%s"), Prefix, *CueName);
	return FSoftObjectPath(FString::Printf(TEXT("/Game/UI/Audio/%s.%s"), *AssetName, *AssetName));
}
