#pragma once
#include "CoreMinimal.h"
#include "Components/Button.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=UMG -ObjectName=Button -FallbackName=Button
#include "DdsNavigationButton.generated.h"

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UDdsNavigationButton : public UButton {
    GENERATED_BODY()
public:
    UDdsNavigationButton();

    UFUNCTION(BlueprintCallable)
    void SetNavigationFocusable(bool bFocusable);
    
};

