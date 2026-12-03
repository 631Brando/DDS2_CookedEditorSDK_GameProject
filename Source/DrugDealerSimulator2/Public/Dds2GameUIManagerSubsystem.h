#pragma once
#include "CoreMinimal.h"
#include "GameUIManagerSubsystem.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonGame -ObjectName=GameUIManagerSubsystem -FallbackName=GameUIManagerSubsystem
#include "Dds2GameUIManagerSubsystem.generated.h"

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UDds2GameUIManagerSubsystem : public UGameUIManagerSubsystem {
    GENERATED_BODY()
public:
    UDds2GameUIManagerSubsystem();

};

