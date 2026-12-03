#include "InputGlyphDeviceTable.h"

FInputGlyphDeviceTable::FInputGlyphDeviceTable() {
    this->DeviceType = EActionBarInputDeviceType::KeyboardMouse;
    this->FallbackGlyph = NULL;
}

