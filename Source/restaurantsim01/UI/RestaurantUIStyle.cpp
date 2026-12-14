#include "UI/RestaurantUIStyle.h"

#include "Systems/ItemNameLibrary.h"

#include "Components/TextBlock.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Font.h"
#include "Misc/PackageName.h"
#include "Styling/CoreStyle.h"
#include "UObject/StrongObjectPtr.h"

DEFINE_LOG_CATEGORY(LogRestaurantUI);

const TCHAR* FRestaurantUIStyle::ProjectFontPath = TEXT("/Game/UI/Fonts/FF_NotoSansTC_Bold_Font.FF_NotoSansTC_Bold_Font");
const TCHAR* FRestaurantUIStyle::ProjectFontRegularPath = TEXT("/Game/UI/Fonts/FF_NotoSansTC_Regular_Font.FF_NotoSansTC_Regular_Font");

const TCHAR* FRestaurantUIStyle::NoDepthWidgetMaterialPath = TEXT("/Game/UI/Materials/M_HUDWidget_NoDepth.M_HUDWidget_NoDepth");

const FLinearColor FRestaurantUIStyle::PanelBackground(0.02f, 0.02f, 0.03f, 0.82f);
const FLinearColor FRestaurantUIStyle::TextPrimary(1.f, 1.f, 1.f, 1.f);
const FLinearColor FRestaurantUIStyle::TextDim(0.7f, 0.7f, 0.72f, 1.f);
const FLinearColor FRestaurantUIStyle::BarBackground(0.15f, 0.15f, 0.15f, 0.9f);
const FLinearColor FRestaurantUIStyle::SlotBackground(0.1f, 0.1f, 0.12f, 0.96f);
const FLinearColor FRestaurantUIStyle::Highlight(1.f, 0.85f, 0.1f, 1.f);
const FLinearColor FRestaurantUIStyle::Good(0.15f, 0.85f, 0.25f, 1.f);
const FLinearColor FRestaurantUIStyle::Warning(1.f, 0.78f, 0.05f, 1.f);
const FLinearColor FRestaurantUIStyle::Danger(0.95f, 0.15f, 0.1f, 1.f);

const FLinearColor FRestaurantUIStyle::ItemIngredient(0.95f, 0.55f, 0.15f, 1.f); // 橘
const FLinearColor FRestaurantUIStyle::ItemPrepared(0.55f, 0.85f, 0.3f, 1.f);    // 淺綠
const FLinearColor FRestaurantUIStyle::ItemDrink(0.6f, 0.38f, 0.22f, 1.f);       // 咖啡色
const FLinearColor FRestaurantUIStyle::ItemDish(0.95f, 0.25f, 0.45f, 1.f);       // 桃紅
const FLinearColor FRestaurantUIStyle::ItemOther(0.55f, 0.6f, 0.7f, 1.f);        // 灰藍

namespace
{
	UFont* TryLoadFont(const TCHAR* ObjectPath)
	{
		const FString PackageName = FPackageName::ObjectPathToPackageName(FString(ObjectPath));
		if (!FPackageName::DoesPackageExist(PackageName))
		{
			return nullptr;
		}
		return LoadObject<UFont>(nullptr, ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	UFont* LoadProjectFont(bool bBold)
	{
		// 只找一次；資源不存在時不要每次都去讀檔、也不要在 Log 刷警告
		static bool bSearched = false;
		static TStrongObjectPtr<UFont> Bold;
		static TStrongObjectPtr<UFont> Regular;
		if (!bSearched)
		{
			bSearched = true;
			Bold.Reset(TryLoadFont(FRestaurantUIStyle::ProjectFontPath));
			Regular.Reset(TryLoadFont(FRestaurantUIStyle::ProjectFontRegularPath));
		}
		UFont* Preferred = bBold ? Bold.Get() : Regular.Get();
		return Preferred ? Preferred : (Bold.IsValid() ? Bold.Get() : Regular.Get());
	}
}

FSlateFontInfo FRestaurantUIStyle::GetFont(int32 Size, bool bBold)
{
	if (UFont* Font = LoadProjectFont(bBold))
	{
		// 每個 Font 只有一個 Typeface，用 NAME_None 取預設的那個
		return FSlateFontInfo(Font, Size);
	}
	return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
}

bool FRestaurantUIStyle::IsUsingProjectFont()
{
	return LoadProjectFont(true) != nullptr;
}

FSlateBrush FRestaurantUIStyle::MakeRoundedBrush(const FLinearColor& Color, float Radius, const FLinearColor& OutlineColor, float OutlineWidth)
{
	FSlateBrush Brush;
	Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
	Brush.TintColor = FSlateColor(Color);
	Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
	Brush.OutlineSettings.Color = FSlateColor(OutlineColor);
	Brush.OutlineSettings.Width = OutlineWidth;
	return Brush;
}

void FRestaurantUIStyle::StyleText(UTextBlock* Text, int32 FontSize, bool bBold)
{
	if (!Text)
	{
		return;
	}
	Text->SetFont(GetFont(FontSize, bBold));
	Text->SetColorAndOpacity(FSlateColor(TextPrimary));
	Text->SetShadowOffset(FVector2D(2.f, 2.f));
	Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
}

FLinearColor FRestaurantUIStyle::GetItemCategoryColor(ERestaurantItem Item)
{
	using E = ERestaurantItem;
	switch (Item)
	{
	case E::None:
		return FLinearColor::Transparent;

	case E::Egg:
	case E::Scallion:
	case E::Rice:
	case E::Meat:
	case E::Sauce:
	case E::Vegetable:
		return ItemIngredient;

	case E::ChoppedScallion:
	case E::WashedVegetable:
		return ItemPrepared;

	case E::Coffee:
		return ItemDrink;

	case E::EggFriedRice:
	case E::BeefBrisketRice:
	case E::SauceStirFryMeat:
	case E::Salad:
		return ItemDish;

	default:
		return ItemOther; // 髒碗、打掃用具、乾淨的碗，以及之後新增的物品
	}
}

UTexture2D* FRestaurantUIStyle::FindItemIcon(ERestaurantItem Item)
{
	if (Item == ERestaurantItem::None)
	{
		return nullptr;
	}

	// 只找一次；不存在時不要每次都讀檔、也不要在 Log 刷警告
	static TMap<ERestaurantItem, TStrongObjectPtr<UTexture2D>> Found;
	static TSet<ERestaurantItem> Missing;
	if (const TStrongObjectPtr<UTexture2D>* Cached = Found.Find(Item))
	{
		return Cached->Get();
	}
	if (Missing.Contains(Item))
	{
		return nullptr;
	}

	const FString Code = UItemNameLibrary::GetItemCodeName(Item);
	const FString Candidates[] = {
		FString::Printf(TEXT("/Game/UI/Icons/T_Item_%s"), *Code),
		FString::Printf(TEXT("/Game/Art/Textures/Icons/T_Icon_%s"), *Code),
	};
	for (const FString& PackageName : Candidates)
	{
		if (!FPackageName::DoesPackageExist(PackageName))
		{
			continue;
		}
		const FString ObjectPath = PackageName + TEXT(".") + FPackageName::GetShortName(PackageName);
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Found.Add(Item, TStrongObjectPtr<UTexture2D>(Texture));
			UE_LOG(LogRestaurantUI, Log, TEXT("Icons: %s -> %s"), *Code, *PackageName);
			return Texture;
		}
	}

	Missing.Add(Item);
	UE_LOG(LogRestaurantUI, Log, TEXT("Icons: no icon for %s (text only)"), *Code);
	return nullptr;
}

void FRestaurantUIStyle::SetupWorldWidget(UWidgetComponent* Widget)
{
	if (!Widget)
	{
		return;
	}
	Widget->SetWidgetSpace(EWidgetSpace::World); // VR 一定要 World，Screen 在頭盔裡看不到
	Widget->SetBlendMode(EWidgetBlendMode::Transparent);
	Widget->SetTwoSided(false);
	Widget->SetDrawAtDesiredSize(false);
	Widget->SetPivot(FVector2D(0.5f, 0.5f));
	Widget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Widget->SetCollisionResponseToAllChannels(ECR_Ignore);
	Widget->SetGenerateOverlapEvents(false);
	Widget->SetCastShadow(false);
	Widget->SetReceivesDecals(false);
	Widget->CanCharacterStepUpOn = ECB_No;
	Widget->SetTickWhenOffscreen(true);
	Widget->SetManuallyRedraw(true);                         // 不要每幀重繪：資料變動或動畫中才 RequestRedraw()
	Widget->PrimaryComponentTick.bTickEvenWhenPaused = true; // 暫停中也要能重繪
	Widget->SetTranslucentSortPriority(100);                 // 跟其他半透明物件（例如客人頭上的氣泡）重疊時畫在上面
}

UMaterialInterface* FRestaurantUIStyle::GetNoDepthWidgetMaterial()
{
	// 只找一次（找不到也記住，不要每次都讀檔）
	static bool bSearched = false;
	static TStrongObjectPtr<UMaterialInterface> Cached;
	if (!bSearched)
	{
		bSearched = true;
		const FString PackageName = FPackageName::ObjectPathToPackageName(FString(NoDepthWidgetMaterialPath));
		if (FPackageName::DoesPackageExist(PackageName))
		{
			Cached.Reset(LoadObject<UMaterialInterface>(nullptr, NoDepthWidgetMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet));
		}
	}
	return Cached.Get();
}

bool FRestaurantUIStyle::ComputeFloatingMenuPlacement(const UObject* WorldContext, const AActor* IgnoreActor, const FVector2D& DesignSize,
	float WorldWidth, float Distance, float MinDistance, float GazePixelY, FFloatingMenuPlacement& Out)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}

	APawn* Pawn = UGameplayStatics::GetPlayerPawn(WorldContext, 0);
	const UCameraComponent* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
	FVector Eye;
	FRotator View;
	if (Camera)
	{
		Eye = Camera->GetComponentLocation();
		View = Camera->GetComponentRotation();
	}
	else if (const APlayerCameraManager* Manager = UGameplayStatics::GetPlayerCameraManager(WorldContext, 0))
	{
		Eye = Manager->GetCameraLocation();
		View = Manager->GetCameraRotation();
	}
	else
	{
		return false;
	}

	FVector Forward = View.Vector();
	Forward.Z = 0.f;
	if (!Forward.Normalize())
	{
		Forward = FVector::ForwardVector;
	}

	Out.Distance = Distance;
	Out.bMovedCloser = false;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RestaurantFloatingMenu), false, Pawn);
	if (IgnoreActor)
	{
		Params.AddIgnoredActor(IgnoreActor);
	}
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Eye, Eye + Forward * Distance, ECC_Visibility, Params))
	{
		Out.Distance = FMath::Max(Hit.Distance - 15.f, MinDistance);
		Out.bMovedCloser = true;
	}

	const float DistanceRatio = Out.Distance / FMath::Max(Distance, 1.f);
	Out.Scale = WorldWidth / FMath::Max(DesignSize.X, 1.f) * DistanceRatio;

	// 選單中心比眼睛低一點，讓視線落在 GazePixelY 那一列
	const float DropCm = (DesignSize.Y * 0.5f - GazePixelY) * Out.Scale;
	Out.ActorTransform = FTransform((-Forward).Rotation(), Eye + Forward * Out.Distance - FVector::UpVector * DropCm);
	return true;
}

FTransform FRestaurantUIStyle::ComputeHandPanelTransform(const FVector& Eye, const FVector& CameraRight, const FVector& Hand, float RightCm, float UpCm)
{
	const FVector Forward = (Hand - Eye).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector); // 眼睛 → 手

	// 右方向：相機的右邊（拿掉歪頭），再修正成跟視線垂直。低頭看正下方的手時也算得出來
	const FVector FlatRight = FVector(CameraRight.X, CameraRight.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
	FVector Right = FlatRight - FVector::DotProduct(FlatRight, Forward) * Forward;
	if (!Right.Normalize(0.01f))
	{
		Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal(); // 手在正側邊
	}
	const FVector Up = FVector::CrossProduct(Forward, Right);

	const FVector Location = Hand + Right * RightCm + Up * UpCm;

	// 面向眼睛。平常上緣保持水平；低頭看幾乎正下方時「世界的上方」會亂轉，慢慢換成視線的上方
	const FVector ToEye = (Eye - Location).GetSafeNormal(UE_SMALL_NUMBER, -Forward);
	const FVector UpHint = FMath::Lerp(FVector::UpVector, Up, FMath::SmoothStep(0.8f, 0.97f, static_cast<float>(FMath::Abs(ToEye.Z))));
	return FTransform(FRotationMatrix::MakeFromXZ(ToEye, UpHint).ToQuat(), Location);
}
