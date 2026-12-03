#pragma once
#include "CoreMinimal.h"
#include "CommonSessionSubsystem.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonUser -ObjectName=CommonSessionSubsystem -FallbackName=CommonSessionSubsystem
#include "Dds2SessionSubsystem.generated.h"

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UDds2SessionSubsystem : public UCommonSessionSubsystem {
    GENERATED_BODY()
public:
    UDds2SessionSubsystem();

};

