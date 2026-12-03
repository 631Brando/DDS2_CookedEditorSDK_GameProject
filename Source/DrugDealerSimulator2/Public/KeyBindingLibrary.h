#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=BlueprintFunctionLibrary -FallbackName=BlueprintFunctionLibrary
#include "EnhancedActionKeyMapping.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=EnhancedInput -ObjectName=EnhancedActionKeyMapping -FallbackName=EnhancedActionKeyMapping
#include "InputCoreTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=InputCore -ObjectName=Key -FallbackName=Key
#include "KeyBindingLibrary.generated.h"

class APlayerController;
class UInputAction;
class UInputMappingContext;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UKeyBindingLibrary : public UBlueprintFunctionLibrary {
    GENERATED_BODY()
public:
    UKeyBindingLibrary();

    UFUNCTION(BlueprintCallable)
    static bool ResetKeyBindings(APlayerController* PlayerController, UInputMappingContext* Context, UInputMappingContext* Defaults);
    
    UFUNCTION(BlueprintCallable)
    static bool RemapActionKey(UInputMappingContext* Context, const UInputAction* Action, FKey OldKey, FKey NewKey);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool DoActionsShareKey(const APlayerController* PlayerController, const UInputAction* ActionA, const UInputAction* ActionB, bool bGamepadKeys);
    
    UFUNCTION(BlueprintCallable)
    static int32 ApplySavedKeyBindings(UInputMappingContext* Context, const TArray<FEnhancedActionKeyMapping>& SavedMappings, bool bApplyGamepadKeys);
    
};

