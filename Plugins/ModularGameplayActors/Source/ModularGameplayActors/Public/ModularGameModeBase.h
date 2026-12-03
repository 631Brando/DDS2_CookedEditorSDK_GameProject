#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=GameModeBase -FallbackName=GameModeBase
#include "ModularGameModeBase.generated.h"

UCLASS(Blueprintable, NonTransient)
class MODULARGAMEPLAYACTORS_API AModularGameModeBase : public AGameModeBase {
    GENERATED_BODY()
public:
    AModularGameModeBase(const FObjectInitializer& ObjectInitializer);

};

