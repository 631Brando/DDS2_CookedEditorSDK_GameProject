#include "DLCBlueprintFunctionLibrary.h"

#if DDS2_PIE_STEAM_PLATFORM
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Windows/WindowsHWrapper.h"

THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
THIRD_PARTY_INCLUDES_END

namespace {
bool HasActiveSteamClient(int32 AppID) {
    const TCHAR* CommandLine = FCommandLine::Get();
    return AppID > 0 && FParse::Param(CommandLine, TEXT("DDS2PIESteamPlatform")) &&
        !FParse::Param(CommandLine, TEXT("NoSteam")) &&
        ::GetModuleHandleW(L"steam_api64.dll") != nullptr && SteamAPI_GetHSteamUser() != 0;
}
}
#endif

UDLCBlueprintFunctionLibrary::UDLCBlueprintFunctionLibrary() {
}

void UDLCBlueprintFunctionLibrary::OpenStore(int32 DLC_AppID) {
#if DDS2_PIE_STEAM_PLATFORM
    if (!HasActiveSteamClient(DLC_AppID)) {
        return;
    }

    if (ISteamFriends* Friends = SteamFriends()) {
        Friends->ActivateGameOverlayToStore(static_cast<AppId_t>(DLC_AppID), k_EOverlayToStoreFlag_None);
    }
#endif
}

bool UDLCBlueprintFunctionLibrary::BIsDlcInstalled(int32 AppID) {
#if DDS2_PIE_STEAM_PLATFORM
    ISteamApps* Apps = HasActiveSteamClient(AppID) ? SteamApps() : nullptr;
    return Apps && Apps->BIsDlcInstalled(static_cast<AppId_t>(AppID));
#else
    return false;
#endif
}

bool UDLCBlueprintFunctionLibrary::BIsAppInstalled(int32 AppID) {
#if DDS2_PIE_STEAM_PLATFORM
    ISteamApps* Apps = HasActiveSteamClient(AppID) ? SteamApps() : nullptr;
    return Apps && Apps->BIsAppInstalled(static_cast<AppId_t>(AppID));
#else
    return false;
#endif
}


