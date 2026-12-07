#include "UI/RestaurantUIStyle.h"

#include "Engine/Font.h"
#include "Misc/PackageName.h"
#include "Styling/CoreStyle.h"
#include "UObject/StrongObjectPtr.h"

DEFINE_LOG_CATEGORY(LogRestaurantUI);

const TCHAR* FRestaurantUIStyle::ProjectFontPath = TEXT("/Game/UI/Fonts/F_RestaurantUI.F_RestaurantUI");

const FLinearColor FRestaurantUIStyle::PanelBackground(0.02f, 0.02f, 0.03f, 0.55f);
const FLinearColor FRestaurantUIStyle::TextPrimary(1.f, 1.f, 1.f, 1.f);
const FLinearColor FRestaurantUIStyle::BarBackground(0.15f, 0.15f, 0.15f, 0.9f);
const FLinearColor FRestaurantUIStyle::Good(0.15f, 0.85f, 0.25f, 1.f);
const FLinearColor FRestaurantUIStyle::Warning(1.f, 0.78f, 0.05f, 1.f);
const FLinearColor FRestaurantUIStyle::Danger(0.95f, 0.15f, 0.1f, 1.f);

namespace
{
	UFont* LoadProjectFont()
	{
		// 只找一次；資源不存在時不要每次都去讀檔、也不要在 Log 刷警告
		static bool bSearched = false;
		static TStrongObjectPtr<UFont> Cached;
		if (!bSearched)
		{
			bSearched = true;
			const FString PackageName = FPackageName::ObjectPathToPackageName(FString(FRestaurantUIStyle::ProjectFontPath));
			if (FPackageName::DoesPackageExist(PackageName))
			{
				if (UFont* Font = LoadObject<UFont>(nullptr, FRestaurantUIStyle::ProjectFontPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					Cached.Reset(Font);
				}
			}
		}
		return Cached.Get();
	}
}

FSlateFontInfo FRestaurantUIStyle::GetFont(int32 Size, bool bBold)
{
	if (UFont* Font = LoadProjectFont())
	{
		return FSlateFontInfo(Font, Size, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	}
	return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
}

bool FRestaurantUIStyle::IsUsingProjectFont()
{
	return LoadProjectFont() != nullptr;
}
