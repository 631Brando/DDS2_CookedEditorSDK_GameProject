#pragma once
#include "CoreMinimal.h"
#include "CommonLocalPlayer.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonGame -ObjectName=CommonLocalPlayer -FallbackName=CommonLocalPlayer
#include "Dds2CommonLocalPlayer.generated.h"

class APlayerController;
class UInputMappingContext;

UCLASS(Blueprintable, NonTransient)
class DRUGDEALERSIMULATOR2_API UDds2CommonLocalPlayer : public UCommonLocalPlayer {
    GENERATED_BODY()
public:
private:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    UInputMappingContext* InputMappingContext;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TWeakObjectPtr<APlayerController> LastBoundPC;
    
public:
    UDds2CommonLocalPlayer();

};

