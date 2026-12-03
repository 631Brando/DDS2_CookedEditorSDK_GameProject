#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=GameModeBase -FallbackName=GameModeBase
#include "MainMenuGameMode.generated.h"

UCLASS(Blueprintable, NonTransient)
class DRUGDEALERSIMULATOR2_API AMainMenuGameMode : public AGameModeBase {
    GENERATED_BODY()
public:
    AMainMenuGameMode(const FObjectInitializer& ObjectInitializer);

};

