#include "ActionBarSettings.h"

UActionBarSettings::UActionBarSettings() {
    this->DefaultGamepadGlyphDevice = EActionBarInputDeviceType::Xbox;
    this->bRefreshWhenEnhancedInputMappingsRebuild = true;
    this->bRefreshWhenInputDeviceChanges = true;
}


