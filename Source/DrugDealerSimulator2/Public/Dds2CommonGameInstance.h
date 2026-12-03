#pragma once
#include "CoreMinimal.h"
#include "CommonGameInstance.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonGame -ObjectName=CommonGameInstance -FallbackName=CommonGameInstance
#include "Dds2CommonGameInstance.generated.h"

UCLASS(Blueprintable, NonTransient)
class DRUGDEALERSIMULATOR2_API UDds2CommonGameInstance : public UCommonGameInstance {
    GENERATED_BODY()
public:
    UDds2CommonGameInstance();

};

