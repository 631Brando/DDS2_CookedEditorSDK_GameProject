#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=GameModeBase -FallbackName=GameModeBase
#include "GameFramework/OnlineReplStructs.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=UniqueNetIdRepl -FallbackName=UniqueNetIdRepl
#include "DrugDealerSimulator2GameModeBase.generated.h"

class URamaSaveComponent;

UCLASS(Blueprintable, NonTransient)
class DRUGDEALERSIMULATOR2_API ADrugDealerSimulator2GameModeBase : public AGameModeBase {
    GENERATED_BODY()
public:
    ADrugDealerSimulator2GameModeBase(const FObjectInitializer& ObjectInitializer);
    void PostInitializeComponents() override;

    UFUNCTION(BlueprintCallable)
    void PostActorFullyLoaded(URamaSaveComponent* RamaSaveComponent, const FString& LevelPackageName);
    
protected:
    UFUNCTION(BlueprintCallable, BlueprintImplementableEvent)
    void BP_PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueID, FString& ErrorMessage);
    
};

