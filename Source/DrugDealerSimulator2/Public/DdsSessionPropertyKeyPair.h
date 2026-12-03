#pragma once
#include "CoreMinimal.h"
#include "DdsSessionPropertyKeyPair.generated.h"

USTRUCT(BlueprintType)
struct FDdsSessionPropertyKeyPair {
    GENERATED_BODY()
public:
    // Native-only: the live build (27074167) reflects no properties on this struct, so these stay
    // out of the reflected layout cooked data is read against. Only CreateDdsSession reads them.
    FName Key;

    FString StringValue;

    int32 IntValue = 0;

    bool bIsInt = false;

    DRUGDEALERSIMULATOR2_API FDdsSessionPropertyKeyPair();
};

