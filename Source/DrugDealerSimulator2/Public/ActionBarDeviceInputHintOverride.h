#pragma once
#include "CoreMinimal.h"
#include "ActionBarInputHintToken.h"
#include "EActionBarInputDeviceType.h"
#include "ActionBarDeviceInputHintOverride.generated.h"

USTRUCT(BlueprintType)
struct FActionBarDeviceInputHintOverride {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    EActionBarInputDeviceType DeviceType;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TArray<FActionBarInputHintToken> Tokens;
    
    DRUGDEALERSIMULATOR2_API FActionBarDeviceInputHintOverride();
};

