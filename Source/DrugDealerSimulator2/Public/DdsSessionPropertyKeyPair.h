#pragma once
#include "CoreMinimal.h"
#include "DdsSessionPropertyKeyPair.generated.h"

USTRUCT(BlueprintType)
struct FDdsSessionPropertyKeyPair {
    GENERATED_BODY()
public:
    UPROPERTY(Transient)
    FName Key;

    UPROPERTY(Transient)
    FString StringValue;

    UPROPERTY(Transient)
    int32 IntValue = 0;

    UPROPERTY(Transient)
    bool bIsInt = false;

    DRUGDEALERSIMULATOR2_API FDdsSessionPropertyKeyPair();
};

