#include "ActionBarActionData.h"

UActionBarActionData::UActionBarActionData() {
    this->InputAction = NULL;
    this->Priority = 0;
    this->bHideWhenNoInputToShow = false;
    this->ShowOnlyWhileWidgetShown = NULL;
}

bool UActionBarActionData::HasInputHintOverrideForDevice(EActionBarInputDeviceType DeviceType) const {
    return false;
}

bool UActionBarActionData::HasInputHintOverride() const {
    return false;
}

int32 UActionBarActionData::GetPriority() const {
    return 0;
}

TArray<FActionBarInputHintToken> UActionBarActionData::GetInputHintOverrideForDevice(EActionBarInputDeviceType DeviceType) const {
    return TArray<FActionBarInputHintToken>();
}

TArray<FActionBarInputHintToken> UActionBarActionData::GetInputHintOverride() const {
    return TArray<FActionBarInputHintToken>();
}

UInputAction* UActionBarActionData::GetInputAction() const {
    return NULL;
}

FText UActionBarActionData::GetDisplayName() const {
    return FText::GetEmpty();
}


