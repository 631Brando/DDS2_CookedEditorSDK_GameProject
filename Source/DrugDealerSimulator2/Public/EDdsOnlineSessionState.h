#pragma once
#include "CoreMinimal.h"
#include "EDdsOnlineSessionState.generated.h"

UENUM(BlueprintType)
enum class EDdsOnlineSessionState : uint8 {
    NoSession,
    Creating,
    Pending,
    Starting,
    InProgress,
    Ending,
    Ended,
    Destroying,
};

