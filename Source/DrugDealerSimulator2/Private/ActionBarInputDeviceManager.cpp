#include "ActionBarInputDeviceManager.h"
#include "ActionBarSettings.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GameFramework/InputSettings.h"
#include "PieActionBar.h"

UActionBarInputDeviceManager::UActionBarInputDeviceManager() {
    this->CurrentInputDeviceType = EActionBarInputDeviceType::KeyboardMouse;
    this->DefaultGamepadGlyphDevice = EActionBarInputDeviceType::Xbox;
    this->LastGamepadDeviceType = EActionBarInputDeviceType::KeyboardMouse;
    this->BoundViewportClient = NULL;
}

void UActionBarInputDeviceManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!PieActionBar::IsRequested()) return;

    const EActionBarInputDeviceType ConfiguredDevice = GetDefault<UActionBarSettings>()->DefaultGamepadGlyphDevice;
    if (ConfiguredDevice != EActionBarInputDeviceType::KeyboardMouse) DefaultGamepadGlyphDevice = ConfiguredDevice;
    if (UInputDeviceSubsystem* Input = UInputDeviceSubsystem::Get()) {
        Input->OnInputHardwareDeviceChanged.AddUniqueDynamic(this, &ThisClass::HandleHardwareInputDeviceChanged);
    }
    RefreshFromInputDeviceSubsystem();
}

void UActionBarInputDeviceManager::Deinitialize()
{
    if (PieActionBar::IsRequested()) {
        if (UInputDeviceSubsystem* Input = UInputDeviceSubsystem::Get()) {
            Input->OnInputHardwareDeviceChanged.RemoveDynamic(this, &ThisClass::HandleHardwareInputDeviceChanged);
        }
    }
    Super::Deinitialize();
}

void UActionBarInputDeviceManager::SetDefaultGamepadGlyphDevice(EActionBarInputDeviceType NewDefaultGamepadGlyphDevice) {
    if (!PieActionBar::IsEnabled(GetLocalPlayer()) ||
        NewDefaultGamepadGlyphDevice == EActionBarInputDeviceType::KeyboardMouse) return;

    DefaultGamepadGlyphDevice = NewDefaultGamepadGlyphDevice;
    RefreshFromInputDeviceSubsystem();
}

void UActionBarInputDeviceManager::SetCurrentInputDeviceType(EActionBarInputDeviceType NewDeviceType) {
    if (!PieActionBar::IsEnabled(GetLocalPlayer()) || CurrentInputDeviceType == NewDeviceType) return;

    const EActionBarInputDeviceType PreviousDevice = CurrentInputDeviceType;
    CurrentInputDeviceType = NewDeviceType;
    if (NewDeviceType != EActionBarInputDeviceType::KeyboardMouse) LastGamepadDeviceType = NewDeviceType;
    OnInputDeviceChanged.Broadcast(PreviousDevice, NewDeviceType);
}

void UActionBarInputDeviceManager::RefreshFromInputDeviceSubsystem() {
    const ULocalPlayer* Player = GetLocalPlayer();
    if (!PieActionBar::IsEnabled(Player)) return;
    const UInputDeviceSubsystem* Input = UInputDeviceSubsystem::Get();
    if (!Input) return;

    const FHardwareDeviceIdentifier Device = Input->GetMostRecentlyUsedHardwareDevice(Player->GetPlatformUserId());
    if (Device.PrimaryDeviceType == EHardwareDevicePrimaryType::KeyboardAndMouse) {
        SetCurrentInputDeviceType(EActionBarInputDeviceType::KeyboardMouse);
    } else if (Device.PrimaryDeviceType == EHardwareDevicePrimaryType::Gamepad) {
        SetCurrentInputDeviceType(DefaultGamepadGlyphDevice);
    }
}

void UActionBarInputDeviceManager::HandleHardwareInputDeviceChanged(FPlatformUserId UserId, FInputDeviceId DeviceID) {
    const ULocalPlayer* Player = GetLocalPlayer();
    if (Player && Player->GetPlatformUserId() == UserId) RefreshFromInputDeviceSubsystem();
}

EActionBarInputDeviceType UActionBarInputDeviceManager::GetGamepadGlyphDeviceType() const {
    if (!PieActionBar::IsEnabled(GetLocalPlayer())) return EActionBarInputDeviceType::KeyboardMouse;
    return LastGamepadDeviceType == EActionBarInputDeviceType::KeyboardMouse ? DefaultGamepadGlyphDevice : LastGamepadDeviceType;
}

EActionBarInputDeviceType UActionBarInputDeviceManager::GetCurrentInputDeviceType() const {
    return PieActionBar::IsEnabled(GetLocalPlayer()) ? CurrentInputDeviceType : EActionBarInputDeviceType::KeyboardMouse;
}


