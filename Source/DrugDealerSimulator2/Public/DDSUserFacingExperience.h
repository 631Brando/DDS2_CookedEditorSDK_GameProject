#pragma once
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CoreUObject -ObjectName=PrimaryAssetId -FallbackName=PrimaryAssetId
#include "Engine/DataAsset.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=PrimaryDataAsset -FallbackName=PrimaryDataAsset
#include "DDSUserFacingExperience.generated.h"

class UCommonSession_HostSessionRequest;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UDDSUserFacingExperience : public UPrimaryDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FPrimaryAssetId MapID;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    int32 MaxPlayerCount;
    
    UDDSUserFacingExperience();

    UFUNCTION(BlueprintCallable, BlueprintPure=false)
    UCommonSession_HostSessionRequest* CreateHostingRequest() const;
    
};

