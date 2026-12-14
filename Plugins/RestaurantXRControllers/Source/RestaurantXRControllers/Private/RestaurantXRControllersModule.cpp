// 讓 UE 的 OpenXR 認得 HTC Vive Focus 3／Vive Cosmos 手把，另外加上 KHR Simple Controller 的按鍵當最後備用（#19）。
//
// UE 5.8 內建的 OpenXR 只認得初代 Vive、Index、Oculus Touch、WMR、Oculus Go；這兩支 HTC 手把要靠
// XR_HTC_vive_focus3_controller_interaction／XR_HTC_vive_cosmos_controller_interaction 這兩個擴充。
// 做法照引擎的 HPMotionController 外掛：註冊 interaction profile 和按鍵名稱，OpenXR 會用按鍵名稱
// （<前綴>_<Left/Right>_<按鍵>_<Click/Axis/X/Y>）自動換成 /user/hand/... 的路徑。
//
// 擴充是「選用」的：執行環境不支援就不註冊那個 profile，不會讓遊戲開不起來。
// 按鍵本身在 /Game/Core/Input/IMC_Restaurant、IMC_RestaurantVR 設定。

#include "CoreMinimal.h"
#include "Features/IModularFeatures.h"
#include "IOpenXRExtensionPlugin.h"
#include "IOpenXRHMDModule.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
#include "OpenXRCore.h"

#define LOCTEXT_NAMESPACE "RestaurantXRControllers"

DEFINE_LOG_CATEGORY_STATIC(LogRestaurantXRControllers, Log, All);

namespace RestaurantXRControllers
{
	struct FKeyDef
	{
		const TCHAR* Name;
		bool bAxis;
	};

	// 每支手把都有的：扳機、握把、蘑菇頭；左手 X／Y／Menu、右手 A／B
	void AddControllerKeys(const TCHAR* Prefix, const FText& DisplayPrefix, bool bHasGripAxis)
	{
		const FName Category(Prefix);
		EKeys::AddMenuCategoryDisplayInfo(Category, DisplayPrefix, TEXT("GraphEditor.PadEvent_16x"));

		TArray<FKeyDef> Defs = {
			{ TEXT("Left_X_Click"), false },
			{ TEXT("Left_Y_Click"), false },
			{ TEXT("Left_Menu_Click"), false },
			{ TEXT("Left_Grip_Click"), false },
			{ TEXT("Left_Trigger_Click"), false },
			{ TEXT("Left_Trigger_Axis"), true },
			{ TEXT("Left_Thumbstick_X"), true },
			{ TEXT("Left_Thumbstick_Y"), true },
			{ TEXT("Left_Thumbstick_Click"), false },
			{ TEXT("Right_A_Click"), false },
			{ TEXT("Right_B_Click"), false },
			{ TEXT("Right_Grip_Click"), false },
			{ TEXT("Right_Trigger_Click"), false },
			{ TEXT("Right_Trigger_Axis"), true },
			{ TEXT("Right_Thumbstick_X"), true },
			{ TEXT("Right_Thumbstick_Y"), true },
			{ TEXT("Right_Thumbstick_Click"), false },
		};
		if (bHasGripAxis)
		{
			Defs.Add({ TEXT("Left_Grip_Axis"), true });
			Defs.Add({ TEXT("Right_Grip_Axis"), true });
		}

		for (const FKeyDef& Def : Defs)
		{
			const FString KeyName = FString::Printf(TEXT("%s_%s"), Prefix, Def.Name);
			const FText Display = FText::Format(LOCTEXT("KeyDisplay", "{0} {1}"), DisplayPrefix, FText::FromString(FString(Def.Name).Replace(TEXT("_"), TEXT(" "))));
			uint32 Flags = FKeyDetails::GamepadKey | FKeyDetails::NotBlueprintBindableKey;
			if (Def.bAxis)
			{
				Flags |= FKeyDetails::Axis1D;
			}
			EKeys::AddKey(FKeyDetails(FKey(*KeyName), Display, Flags, Category));
		}
	}

	void AddSimpleControllerKeys()
	{
		// UE 一定會向執行環境提供 /interaction_profiles/khr/simple_controller（前綴 SimpleController），
		// 但引擎沒有註冊它的按鍵。所有執行環境都支援這個 profile，任何手把至少扳機（select）能用。
		const FName Category(TEXT("SimpleController"));
		const FText DisplayPrefix = LOCTEXT("SimpleController", "OpenXR Simple Controller");
		EKeys::AddMenuCategoryDisplayInfo(Category, DisplayPrefix, TEXT("GraphEditor.PadEvent_16x"));
		for (const TCHAR* Name : { TEXT("Left_Select_Click"), TEXT("Left_Menu_Click"), TEXT("Right_Select_Click"), TEXT("Right_Menu_Click") })
		{
			const FString KeyName = FString::Printf(TEXT("SimpleController_%s"), Name);
			EKeys::AddKey(FKeyDetails(FKey(*KeyName),
				FText::Format(LOCTEXT("KeyDisplay", "{0} {1}"), DisplayPrefix, FText::FromString(FString(Name).Replace(TEXT("_"), TEXT(" ")))),
				FKeyDetails::GamepadKey | FKeyDetails::NotBlueprintBindableKey, Category));
		}
	}
}

class FRestaurantXRControllersModule : public IModuleInterface, public IOpenXRExtensionPlugin
{
public:
	virtual void StartupModule() override
	{
		IModularFeatures::Get().RegisterModularFeature(IOpenXRExtensionPlugin::GetModularFeatureName(), GetFeaturePointer());

		RestaurantXRControllers::AddControllerKeys(TEXT("ViveFocus3"), LOCTEXT("ViveFocus3", "Vive Focus 3"), /*bHasGripAxis=*/true);
		RestaurantXRControllers::AddControllerKeys(TEXT("ViveCosmos"), LOCTEXT("ViveCosmos", "Vive Cosmos"), /*bHasGripAxis=*/false);
		RestaurantXRControllers::AddSimpleControllerKeys();
	}

	virtual void ShutdownModule() override
	{
		IModularFeatures::Get().UnregisterModularFeature(IOpenXRExtensionPlugin::GetModularFeatureName(), GetFeaturePointer());
	}

	virtual FString GetDisplayName() override
	{
		return FString(TEXT("Restaurant XR Controllers"));
	}

	virtual bool GetOptionalExtensions(TArray<const ANSICHAR*>& OutExtensions) override
	{
		OutExtensions.Add(XR_HTC_VIVE_FOCUS3_CONTROLLER_INTERACTION_EXTENSION_NAME);
		OutExtensions.Add(XR_HTC_VIVE_COSMOS_CONTROLLER_INTERACTION_EXTENSION_NAME);
		return true;
	}

	virtual void PostCreateInstance(XrInstance InInstance) override
	{
		Focus3Profile = XR_NULL_PATH;
		CosmosProfile = XR_NULL_PATH;

		const bool bFocus3 = IOpenXRHMDModule::Get().IsExtensionEnabled(TEXT(XR_HTC_VIVE_FOCUS3_CONTROLLER_INTERACTION_EXTENSION_NAME));
		const bool bCosmos = IOpenXRHMDModule::Get().IsExtensionEnabled(TEXT(XR_HTC_VIVE_COSMOS_CONTROLLER_INTERACTION_EXTENSION_NAME));
		if (bFocus3 && XR_FAILED(xrStringToPath(InInstance, "/interaction_profiles/htc/vive_focus3_controller", &Focus3Profile)))
		{
			Focus3Profile = XR_NULL_PATH;
		}
		if (bCosmos && XR_FAILED(xrStringToPath(InInstance, "/interaction_profiles/htc/vive_cosmos_controller", &CosmosProfile)))
		{
			CosmosProfile = XR_NULL_PATH;
		}
		UE_LOG(LogRestaurantXRControllers, Log, TEXT("RestaurantXRControllers: Focus 3 controller %s, Cosmos controller %s"),
			Focus3Profile != XR_NULL_PATH ? TEXT("supported") : TEXT("not supported by this runtime"),
			CosmosProfile != XR_NULL_PATH ? TEXT("supported") : TEXT("not supported by this runtime"));
	}

	virtual bool GetInteractionProfiles(XrInstance InInstance, TArray<FString>& OutKeyPrefixes, TArray<XrPath>& OutPaths, TArray<bool>& OutHasHaptics) override
	{
		if (Focus3Profile != XR_NULL_PATH)
		{
			OutKeyPrefixes.Add(TEXT("ViveFocus3"));
			OutPaths.Add(Focus3Profile);
			OutHasHaptics.Add(true);
		}
		if (CosmosProfile != XR_NULL_PATH)
		{
			OutKeyPrefixes.Add(TEXT("ViveCosmos"));
			OutPaths.Add(CosmosProfile);
			OutHasHaptics.Add(true);
		}
		return OutPaths.Num() > 0;
	}

private:
	/**
	 * 不能用 RegisterOpenXRExtensionModularFeature()：IModularFeature 是空的基底類別，
	 * MSVC 14.52（比 UE 5.8 建議的 14.50 新）把 IOpenXRExtensionPlugin* 轉成 IModularFeature* 時位移 7 byte，
	 * Epic 預先編好的 OpenXRHMD 用的是位移 8（空的基底放在 vtable 指標後面），轉回來指標就錯了，
	 * 一開 OpenXR 就當機（FOpenXRHMDModule::InitInstance）。這裡照 Epic 的位移自己算，換哪個版本的 Visual Studio 編譯都一樣。
	 */
	IModularFeature* GetFeaturePointer()
	{
		static_assert(sizeof(IOpenXRExtensionPlugin) == sizeof(void*), "IOpenXRExtensionPlugin layout changed: re-check the IModularFeature offset");
		return reinterpret_cast<IModularFeature*>(reinterpret_cast<char*>(static_cast<IOpenXRExtensionPlugin*>(this)) + sizeof(void*));
	}

	XrPath Focus3Profile = XR_NULL_PATH;
	XrPath CosmosProfile = XR_NULL_PATH;
};

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FRestaurantXRControllersModule, RestaurantXRControllers)
