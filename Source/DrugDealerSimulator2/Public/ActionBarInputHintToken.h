#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=InputCore -ObjectName=Key -FallbackName=Key
#include "EActionBarInputHintTokenType.h"
#include "ActionBarInputHintToken.generated.h"

USTRUCT(BlueprintType)
struct FActionBarInputHintToken {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    EActionBarInputHintTokenType Type;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FKey Key;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FText Text;
    
    DRUGDEALERSIMULATOR2_API FActionBarInputHintToken();
};

