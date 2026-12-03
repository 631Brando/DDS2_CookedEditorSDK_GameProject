#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameSession.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=GameSession -FallbackName=GameSession
#include "Dds2GameSession.generated.h"

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API ADds2GameSession : public AGameSession {
    GENERATED_BODY()
public:
    ADds2GameSession(const FObjectInitializer& ObjectInitializer);

};

