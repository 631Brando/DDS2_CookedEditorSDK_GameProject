#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=BlueprintFunctionLibrary -FallbackName=BlueprintFunctionLibrary
#include "ActivitiesHelperBPFL.generated.h"

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UActivitiesHelperBPFL : public UBlueprintFunctionLibrary {
    GENERATED_BODY()
public:
    UActivitiesHelperBPFL();

    UFUNCTION(BlueprintCallable)
    static void SetActivityAvailability(const FString& ActivityId, bool bAvailable);
    
    UFUNCTION(BlueprintCallable)
    static void ResetAllActiveActivitiesDEV();
    
    UFUNCTION(BlueprintCallable)
    static void ReportPS5ActivityPercent(const FString& ActivityId, int32 Percent);
    
};

