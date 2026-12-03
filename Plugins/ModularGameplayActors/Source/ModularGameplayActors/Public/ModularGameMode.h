#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameMode.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=GameMode -FallbackName=GameMode
#include "ModularGameMode.generated.h"

UCLASS(Blueprintable, NonTransient)
class MODULARGAMEPLAYACTORS_API AModularGameMode : public AGameMode {
    GENERATED_BODY()
public:
    AModularGameMode(const FObjectInitializer& ObjectInitializer);

};

