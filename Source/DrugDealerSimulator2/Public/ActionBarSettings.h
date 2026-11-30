#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=DeveloperSettings -ObjectName=DeveloperSettings -FallbackName=DeveloperSettings
#include "EActionBarInputDeviceType.h"
#include "ActionBarSettings.generated.h"

class UInputGlyphDatabase;

UCLASS(Blueprintable, DefaultConfig, Config=Game)
class DRUGDEALERSIMULATOR2_API UActionBarSettings : public UDeveloperSettings {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, Config, EditAnywhere, meta=(AllowPrivateAccess=true))
    TSoftObjectPtr<UInputGlyphDatabase> DefaultGlyphDatabase;
    
    UPROPERTY(BlueprintReadWrite, Config, EditAnywhere, meta=(AllowPrivateAccess=true))
    EActionBarInputDeviceType DefaultGamepadGlyphDevice;
    
    UPROPERTY(BlueprintReadWrite, Config, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bRefreshWhenEnhancedInputMappingsRebuild;
    
    UPROPERTY(BlueprintReadWrite, Config, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bRefreshWhenInputDeviceChanges;
    
    UActionBarSettings();

};

