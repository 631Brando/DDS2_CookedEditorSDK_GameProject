#include "ActionBarGlyphResolver.h"

UActionBarGlyphResolver::UActionBarGlyphResolver() {
}

TArray<FKey> UActionBarGlyphResolver::ResolveKeysForAction(ULocalPlayer* LocalPlayer, UInputAction* InputAction, EActionBarInputDeviceType DeviceType) {
    return TArray<FKey>();
}

TArray<FActionBarGlyphData> UActionBarGlyphResolver::ResolveGlyphsForAction(ULocalPlayer* LocalPlayer, UInputAction* InputAction, UInputGlyphDatabase* GlyphDatabase, EActionBarInputDeviceType DeviceType) {
    return TArray<FActionBarGlyphData>();
}

bool UActionBarGlyphResolver::IsKeyCompatibleWithInputDevice(const FKey& Key, EActionBarInputDeviceType DeviceType) {
    return false;
}


