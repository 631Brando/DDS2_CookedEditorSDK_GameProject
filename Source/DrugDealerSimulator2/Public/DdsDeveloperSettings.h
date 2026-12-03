#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=DeveloperSettings -ObjectName=DeveloperSettings -FallbackName=DeveloperSettings
#include "DdsDeveloperSettings.generated.h"

class UDataTable;
class UDdsDeveloperSettings;

UCLASS(Blueprintable, DefaultConfig, Config=DdsGame)
class DRUGDEALERSIMULATOR2_API UDdsDeveloperSettings : public UDeveloperSettings {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, Config, EditAnywhere, meta=(AllowPrivateAccess=true))
    TSoftObjectPtr<UDataTable> ItemDatabase;
    
    UPROPERTY(BlueprintReadWrite, Config, EditAnywhere, meta=(AllowPrivateAccess=true))
    TSoftObjectPtr<UDataTable> DlcDatabase;
    
    UPROPERTY(BlueprintReadWrite, Config, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bPreserveInvalidHideoutEquipment;
    
    UDdsDeveloperSettings();

    UFUNCTION(BlueprintCallable, BlueprintPure)
    static UDdsDeveloperSettings* Get();
    
};

