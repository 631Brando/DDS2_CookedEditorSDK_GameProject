#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=Character -FallbackName=Character
#include "ModularCharacter.generated.h"

UCLASS(Blueprintable)
class MODULARGAMEPLAYACTORS_API AModularCharacter : public ACharacter {
    GENERATED_BODY()
public:
    AModularCharacter(const FObjectInitializer& ObjectInitializer);

};

