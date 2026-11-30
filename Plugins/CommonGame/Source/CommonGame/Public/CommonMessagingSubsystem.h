#pragma once
#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=LocalPlayerSubsystem -FallbackName=LocalPlayerSubsystem
#include "CommonMessagingSubsystem.generated.h"

UCLASS(Blueprintable, Config=Game)
class COMMONGAME_API UCommonMessagingSubsystem : public ULocalPlayerSubsystem {
    GENERATED_BODY()
public:
    UCommonMessagingSubsystem();

};

