#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=DeveloperSettings -ObjectName=DeveloperSettings -FallbackName=DeveloperSettings
#include "DeveloperUISettings.generated.h"

UCLASS(Blueprintable, DefaultConfig, Config=Game)
class DRUGDEALERSIMULATOR2_API UDeveloperUISettings : public UDeveloperSettings {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, Config, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bUseNewUI;
    
    UDeveloperUISettings();

};

