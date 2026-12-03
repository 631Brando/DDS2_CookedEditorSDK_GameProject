#include "ActionBarActionData.h"
#include "PieActionBar.h"

UActionBarActionData::UActionBarActionData() {
    this->InputAction = NULL;
    this->Priority = 0;
    this->bHideWhenNoInputToShow = false;
    this->ShowOnlyWhileWidgetShown = NULL;
}

bool UActionBarActionData::HasInputHintOverrideForDevice(EActionBarInputDeviceType DeviceType) const {
    return PieActionBar::IsRequested() && DeviceInputHintOverrides.ContainsByPredicate(
        [DeviceType](const FActionBarDeviceInputHintOverride& Override) { return Override.DeviceType == DeviceType; });
}

bool UActionBarActionData::HasInputHintOverride() const {
    return PieActionBar::IsRequested() && !DefaultInputHintOverride.IsEmpty();
}

int32 UActionBarActionData::GetPriority() const {
    return PieActionBar::IsRequested() ? Priority : 0;
}

TArray<FActionBarInputHintToken> UActionBarActionData::GetInputHintOverrideForDevice(EActionBarInputDeviceType DeviceType) const {
    if (PieActionBar::IsRequested()) {
        const FActionBarDeviceInputHintOverride* Override = DeviceInputHintOverrides.FindByPredicate(
            [DeviceType](const FActionBarDeviceInputHintOverride& Entry) { return Entry.DeviceType == DeviceType; });
        if (Override) return Override->Tokens;
    }
    return {};
}

TArray<FActionBarInputHintToken> UActionBarActionData::GetInputHintOverride() const {
    return PieActionBar::IsRequested() ? DefaultInputHintOverride : TArray<FActionBarInputHintToken>();
}

UInputAction* UActionBarActionData::GetInputAction() const {
    return PieActionBar::IsRequested() ? InputAction : nullptr;
}

FText UActionBarActionData::GetDisplayName() const {
    return PieActionBar::IsRequested() ? DisplayName : FText::GetEmpty();
}


