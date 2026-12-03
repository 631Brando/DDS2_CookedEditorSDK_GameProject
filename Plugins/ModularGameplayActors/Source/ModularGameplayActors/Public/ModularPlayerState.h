#pragma once
#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=PlayerState -FallbackName=PlayerState
#include "ModularPlayerState.generated.h"

UCLASS(Blueprintable)
class MODULARGAMEPLAYACTORS_API AModularPlayerState : public APlayerState {
    GENERATED_BODY()
public:
    AModularPlayerState(const FObjectInitializer& ObjectInitializer);

};

