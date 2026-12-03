#include "ActionBarInputDeviceManager.h"

UActionBarInputDeviceManager::UActionBarInputDeviceManager() {
    this->CurrentInputDeviceType = EActionBarInputDeviceType::KeyboardMouse;
    this->DefaultGamepadGlyphDevice = EActionBarInputDeviceType::Xbox;
    this->LastGamepadDeviceType = EActionBarInputDeviceType::KeyboardMouse;
    this->BoundViewportClient = NULL;
}

void UActionBarInputDeviceManager::SetDefaultGamepadGlyphDevice(EActionBarInputDeviceType NewDefaultGamepadGlyphDevice) {
}

void UActionBarInputDeviceManager::SetCurrentInputDeviceType(EActionBarInputDeviceType NewDeviceType) {
}

void UActionBarInputDeviceManager::RefreshFromInputDeviceSubsystem() {
}

void UActionBarInputDeviceManager::HandleHardwareInputDeviceChanged(FPlatformUserId UserId, FInputDeviceId DeviceID) {
}

EActionBarInputDeviceType UActionBarInputDeviceManager::GetGamepadGlyphDeviceType() const {
    return EActionBarInputDeviceType::KeyboardMouse;
}

EActionBarInputDeviceType UActionBarInputDeviceManager::GetCurrentInputDeviceType() const {
    return EActionBarInputDeviceType::KeyboardMouse;
}


