#include "KeyBindingLibrary.h"

UKeyBindingLibrary::UKeyBindingLibrary() {
}

bool UKeyBindingLibrary::ResetKeyBindings(APlayerController* PlayerController, UInputMappingContext* Context, UInputMappingContext* Defaults) {
    return false;
}

bool UKeyBindingLibrary::RemapActionKey(UInputMappingContext* Context, const UInputAction* Action, FKey OldKey, FKey NewKey) {
    return false;
}

bool UKeyBindingLibrary::DoActionsShareKey(const APlayerController* PlayerController, const UInputAction* ActionA, const UInputAction* ActionB, bool bGamepadKeys) {
    return false;
}

int32 UKeyBindingLibrary::ApplySavedKeyBindings(UInputMappingContext* Context, const TArray<FEnhancedActionKeyMapping>& SavedMappings, bool bApplyGamepadKeys) {
    return 0;
}


