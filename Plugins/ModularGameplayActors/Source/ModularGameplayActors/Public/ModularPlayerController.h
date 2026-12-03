#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=PlayerController -FallbackName=PlayerController
#include "ModularPlayerController.generated.h"

UCLASS(Blueprintable)
class MODULARGAMEPLAYACTORS_API AModularPlayerController : public APlayerController {
    GENERATED_BODY()
public:
    AModularPlayerController(const FObjectInitializer& ObjectInitializer);

};

