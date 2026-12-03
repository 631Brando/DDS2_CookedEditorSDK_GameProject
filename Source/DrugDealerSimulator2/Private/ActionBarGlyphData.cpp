#include "ActionBarGlyphData.h"

FActionBarGlyphData::FActionBarGlyphData() {
    this->DeviceType = EActionBarInputDeviceType::KeyboardMouse;
    this->Texture = NULL;
    this->bIsTextOnly = false;
}

