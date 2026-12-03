#pragma once
#include "CoreMinimal.h"
#include "CommonPlayerController.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonGame -ObjectName=CommonPlayerController -FallbackName=CommonPlayerController
#include "DdsCommonPlayerController.generated.h"

class APawn;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API ADdsCommonPlayerController : public ACommonPlayerController {
    GENERATED_BODY()
public:
    ADdsCommonPlayerController(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, BlueprintImplementableEvent)
    void ReceivePawnLeavingGame(APawn* aPawn);
    
};

