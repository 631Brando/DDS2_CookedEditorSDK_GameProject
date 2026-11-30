#pragma once
#include "CoreMinimal.h"
#include "EActionBarInputHintTokenType.generated.h"

UENUM(BlueprintType)
enum class EActionBarInputHintTokenType : uint8 {
    Key,
    Text,
};

