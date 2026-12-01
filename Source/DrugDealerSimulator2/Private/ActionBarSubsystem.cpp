#include "ActionBarSubsystem.h"

UActionBarSubsystem::UActionBarSubsystem() {
    this->CurrentContext = NULL;
    this->GlyphDatabase = NULL;
}

void UActionBarSubsystem::ShowGamepadGlyph(UImage* Image, FKey Key) {
}

bool UActionBarSubsystem::ShowAction(UActionBarActionData* ActionData, bool bRefreshImmediately) {
    return false;
}

void UActionBarSubsystem::SetGlyphDatabase(UInputGlyphDatabase* NewGlyphDatabase, bool bRefreshImmediately) {
}

void UActionBarSubsystem::SetContext(UActionBarContext* NewContext, bool bRefreshImmediately) {
}

bool UActionBarSubsystem::SetActionShown(UActionBarActionData* ActionData, bool bShown, bool bRefreshImmediately) {
    return false;
}

void UActionBarSubsystem::Refresh() {
}

bool UActionBarSubsystem::IsActionVisible(UActionBarActionData* ActionData) const {
    return false;
}

bool UActionBarSubsystem::HideAction(UActionBarActionData* ActionData, bool bRefreshImmediately) {
    return false;
}

void UActionBarSubsystem::HandleInputDeviceChanged(EActionBarInputDeviceType PreviousDevice, EActionBarInputDeviceType NewDevice) {
}

void UActionBarSubsystem::HandleEnhancedInputMappingsRebuilt() {
}

UInputGlyphDatabase* UActionBarSubsystem::GetGlyphDatabase() const {
    return NULL;
}

TArray<FActionBarEntryData> UActionBarSubsystem::GetCurrentEntries() const {
    return TArray<FActionBarEntryData>();
}

UActionBarContext* UActionBarSubsystem::GetCurrentContext() const {
    return NULL;
}

TArray<UActionBarActionData*> UActionBarSubsystem::GetActiveActions() const {
    return TArray<UActionBarActionData*>();
}

void UActionBarSubsystem::Clear() {
}


