#pragma once
#include "CoreMinimal.h"
#include "AIController.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=AIModule -ObjectName=AIController -FallbackName=AIController
#include "ModularAIController.generated.h"

UCLASS(Blueprintable)
class MODULARGAMEPLAYACTORS_API AModularAIController : public AAIController {
    GENERATED_BODY()
public:
    AModularAIController(const FObjectInitializer& ObjectInitializer);

};

