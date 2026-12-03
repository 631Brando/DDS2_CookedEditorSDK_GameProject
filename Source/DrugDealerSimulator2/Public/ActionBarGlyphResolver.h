#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=BlueprintFunctionLibrary -FallbackName=BlueprintFunctionLibrary
#include "InputCoreTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=InputCore -ObjectName=Key -FallbackName=Key
#include "ActionBarGlyphData.h"
#include "EActionBarInputDeviceType.h"
#include "ActionBarGlyphResolver.generated.h"

class UInputAction;
class UInputGlyphDatabase;
class ULocalPlayer;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UActionBarGlyphResolver : public UBlueprintFunctionLibrary {
    GENERATED_BODY()
public:
    UActionBarGlyphResolver();

    UFUNCTION(BlueprintCallable)
    static TArray<FKey> ResolveKeysForAction(ULocalPlayer* LocalPlayer, UInputAction* InputAction, EActionBarInputDeviceType DeviceType);
    
    UFUNCTION(BlueprintCallable)
    static TArray<FActionBarGlyphData> ResolveGlyphsForAction(ULocalPlayer* LocalPlayer, UInputAction* InputAction, UInputGlyphDatabase* GlyphDatabase, EActionBarInputDeviceType DeviceType);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool IsKeyCompatibleWithInputDevice(const FKey& Key, EActionBarInputDeviceType DeviceType);
    
};

