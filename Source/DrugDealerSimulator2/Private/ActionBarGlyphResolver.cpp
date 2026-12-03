#include "ActionBarGlyphResolver.h"
#include "EnhancedInputSubsystems.h"
#include "InputGlyphDatabase.h"
#include "PieActionBar.h"

UActionBarGlyphResolver::UActionBarGlyphResolver() {
}

TArray<FKey> UActionBarGlyphResolver::ResolveKeysForAction(ULocalPlayer* LocalPlayer, UInputAction* InputAction, EActionBarInputDeviceType DeviceType) {
    if (!InputAction || !PieActionBar::IsEnabled(LocalPlayer)) return {};
    const UEnhancedInputLocalPlayerSubsystem* Input = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
    if (!Input) return {};

    TArray<FKey> Keys;
    for (const FKey& Key : Input->QueryKeysMappedToAction(InputAction)) {
        if (IsKeyCompatibleWithInputDevice(Key, DeviceType)) Keys.AddUnique(Key);
    }
    return Keys;
}

TArray<FActionBarGlyphData> UActionBarGlyphResolver::ResolveGlyphsForAction(ULocalPlayer* LocalPlayer, UInputAction* InputAction, UInputGlyphDatabase* GlyphDatabase, EActionBarInputDeviceType DeviceType) {
    if (!PieActionBar::IsEnabled(LocalPlayer)) return {};

    const UInputGlyphDatabase* Database = IsValid(GlyphDatabase) ? GlyphDatabase : GetDefault<UInputGlyphDatabase>();
    return Database->ResolveGlyphs(ResolveKeysForAction(LocalPlayer, InputAction, DeviceType), DeviceType);
}

bool UActionBarGlyphResolver::IsKeyCompatibleWithInputDevice(const FKey& Key, EActionBarInputDeviceType DeviceType) {
    return PieActionBar::IsRequested() && Key.IsValid() && !Key.IsTouch() &&
        (Key.IsGamepadKey() == (DeviceType != EActionBarInputDeviceType::KeyboardMouse));
}


