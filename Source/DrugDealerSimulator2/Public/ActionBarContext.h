#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=PrimaryDataAsset -FallbackName=PrimaryDataAsset
#include "ActionBarContext.generated.h"

class UActionBarActionData;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UActionBarContext : public UPrimaryDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TArray<UActionBarActionData*> Actions;
    
    UActionBarContext();

    UFUNCTION(BlueprintCallable, BlueprintPure)
    TArray<UActionBarActionData*> GetActions() const;
    
};

