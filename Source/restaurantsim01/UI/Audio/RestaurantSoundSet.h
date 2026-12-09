// kuoyc：音效設定（哪個事件播哪個聲音、各類音量）。
//
// - 資產在 Content/UI/Audio/DA_RestaurantSounds。換音效：打開它，在 Cues 裡找到事件，把 Variations 換成你的音效檔。
//   一個事件可以放好幾個版本（Variations），每次隨機挑一個，重複播比較不膩。
// - 沒有 DA_RestaurantSounds 時用這個類別的預設值：每個事件預設讀 /Game/UI/Audio/<前綴>_<事件名稱>
//   （例如 VO_CustomerOrder、SFX_DoorBell、UI_GazeConfirm、MUS_Music），所以只要用同樣的名字覆蓋檔案就能換音效。
// - 由 URestaurantAudioSubsystem 讀取，不用放進地圖。

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "RestaurantSoundSet.generated.h"

class USoundBase;

/** 會播音效的事件 */
UENUM(BlueprintType)
enum class ERestaurantSoundCue : uint8
{
	CustomerOrder       UMETA(DisplayName = "客人點餐"),
	CustomerImpatient   UMETA(DisplayName = "客人不耐煩（變黃）"),
	CustomerAngryLeave  UMETA(DisplayName = "客人生氣離開"),
	CustomerThanks      UMETA(DisplayName = "客人道謝（出餐正確）"),
	CustomerWrongItem   UMETA(DisplayName = "客人抱怨（給錯）"),
	CustomerHurt        UMETA(DisplayName = "客人挨打"),
	CustomerKnockedOut  UMETA(DisplayName = "客人被打倒"),
	DoorBell            UMETA(DisplayName = "客人進門門鈴"),
	PunchHit            UMETA(DisplayName = "拳頭打中"),
	GazeConfirm         UMETA(DisplayName = "凝視觸發（選單按鈕、看客人）"),
	PointerHover        UMETA(DisplayName = "光線指到可互動的東西"),
	ItemPickup          UMETA(DisplayName = "物品進物品欄"),
	SlotSelect          UMETA(DisplayName = "切換物品欄格子"),
	RatingUp            UMETA(DisplayName = "加分"),
	RatingDown          UMETA(DisplayName = "扣分"),
	Pause               UMETA(DisplayName = "暫停"),
	Resume              UMETA(DisplayName = "繼續"),
	LevelStart          UMETA(DisplayName = "開始營業"),
	ClosingBell         UMETA(DisplayName = "打烊提醒"),
	LevelCleared        UMETA(DisplayName = "過關"),
	LevelFailed         UMETA(DisplayName = "倒閉"),
	EndingVillain       UMETA(DisplayName = "結局：黑心名廚（沒有音效檔時播過關）"),
	EndingPolice        UMETA(DisplayName = "結局：警察查封（沒有音效檔時播過關）"),
	EndingLegend        UMETA(DisplayName = "結局：都市傳說（沒有音效檔時播過關）"),
	Music               UMETA(DisplayName = "背景音樂（循環）"),
	Ambience            UMETA(DisplayName = "環境音（循環）"),
	Count               UMETA(Hidden)
};

/** 音量分類 */
UENUM(BlueprintType)
enum class ERestaurantSoundCategory : uint8
{
	Voice UMETA(DisplayName = "語音"),
	Sfx   UMETA(DisplayName = "音效"),
	UI    UMETA(DisplayName = "UI"),
	Music UMETA(DisplayName = "音樂"),
};

USTRUCT(BlueprintType)
struct FRestaurantSoundEntry
{
	GENERATED_BODY()

	/** 這個事件的音效；放多個會隨機挑一個 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound")
	TArray<TSoftObjectPtr<USoundBase>> Variations;

	/** 這個事件的音量（再乘上分類音量、總音量） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (ClampMin = "0", ClampMax = "4"))
	float Volume = 1.f;

	/** 每次隨機改變音高的幅度（0.05 = ±5%） */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (ClampMin = "0", ClampMax = "0.5"))
	float PitchJitter = 0.05f;

	/** 同一個事件兩次播放的最短間隔（秒），避免同時觸發時疊在一起 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sound", meta = (ClampMin = "0"))
	float MinInterval = 0.05f;
};

UCLASS(BlueprintType)
class RESTAURANTSIM01_API URestaurantSoundSet : public UDataAsset
{
	GENERATED_BODY()

public:
	URestaurantSoundSet();

	/** 舊的 DA_RestaurantSounds 沒有之後新增的事件：載入時補上預設值 */
	virtual void PostLoad() override;

	/** 每個事件的音效 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TMap<ERestaurantSoundCue, FRestaurantSoundEntry> Cues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volume", meta = (ClampMin = "0", ClampMax = "2"))
	float MasterVolume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volume", meta = (ClampMin = "0", ClampMax = "2"))
	float VoiceVolume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volume", meta = (ClampMin = "0", ClampMax = "2"))
	float SfxVolume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volume", meta = (ClampMin = "0", ClampMax = "2"))
	float UIVolume = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volume", meta = (ClampMin = "0", ClampMax = "2"))
	float MusicVolume = 0.35f;

	/** 暫停時音樂降到多少（倍數） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Volume", meta = (ClampMin = "0", ClampMax = "1"))
	float PausedMusicScale = 0.4f;

	/** 3D 音效（客人、拳頭、門鈴）：這個距離內音量不變（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3D", meta = (ClampMin = "0"))
	float InnerRadius = 150.f;

	/** 3D 音效：超過 InnerRadius 之後再過多遠變成聽不到（cm） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3D", meta = (ClampMin = "100"))
	float FalloffDistance = 1500.f;

	/** 每位客人固定的音高偏移範圍（0.05 = 0.95～1.05）。迷因音效偏太多會聽不出原本的梗，建議不要超過 0.1 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3D", meta = (ClampMin = "0", ClampMax = "0.3"))
	float CustomerPitchVariation = 0.05f;

	/** 客人語音同時最多幾個（多的停掉最舊的） */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "3D", meta = (ClampMin = "1", ClampMax = "8"))
	int32 MaxCustomerVoices = 2;

	float GetCategoryVolume(ERestaurantSoundCategory Category) const;

	static ERestaurantSoundCategory GetCategory(ERestaurantSoundCue Cue);

	/** 預設的音效路徑：/Game/UI/Audio/<前綴>_<事件名稱> */
	static FSoftObjectPath GetDefaultSoundPath(ERestaurantSoundCue Cue);

	/** 一個事件的預設設定（音效路徑、音量、音高變化、最短間隔） */
	static FRestaurantSoundEntry MakeDefaultEntry(ERestaurantSoundCue Cue);

	/** DA_RestaurantSounds 的路徑 */
	static const TCHAR* AssetPath;
};
