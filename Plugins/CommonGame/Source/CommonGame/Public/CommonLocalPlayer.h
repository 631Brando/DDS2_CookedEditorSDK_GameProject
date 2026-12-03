#pragma once
#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=LocalPlayer -FallbackName=LocalPlayer
#include "CommonLocalPlayer.generated.h"

UCLASS(Blueprintable, NonTransient)
class COMMONGAME_API UCommonLocalPlayer : public ULocalPlayer {
    GENERATED_BODY()
public:
    UCommonLocalPlayer();

};

