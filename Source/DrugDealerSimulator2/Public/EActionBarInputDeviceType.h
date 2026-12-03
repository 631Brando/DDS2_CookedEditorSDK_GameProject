#pragma once
#include "CoreMinimal.h"
#include "EActionBarInputDeviceType.generated.h"

UENUM(BlueprintType)
enum class EActionBarInputDeviceType : uint8 {
    KeyboardMouse,
    Xbox,
    PlayStation,
};

