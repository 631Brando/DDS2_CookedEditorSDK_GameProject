#pragma once
#include "CoreMinimal.h"
#include "ECommonUserAvailability.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonUser -ObjectName=ECommonUserAvailability -FallbackName=ECommonUserAvailability
#include "ECommonUserOnlineContext.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonUser -ObjectName=ECommonUserOnlineContext -FallbackName=ECommonUserOnlineContext
#include "ECommonUserPrivilege.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonUser -ObjectName=ECommonUserPrivilege -FallbackName=ECommonUserPrivilege
#include "Engine/GameInstance.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=GameInstance -FallbackName=GameInstance
#include "GameplayTagContainer.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=GameplayTags -ObjectName=GameplayTag -FallbackName=GameplayTag
#include "CommonGameInstance.generated.h"

class UCommonSession_SearchResult;
class UCommonUserInfo;

UCLASS(Abstract, Blueprintable, NonTransient)
class COMMONGAME_API UCommonGameInstance : public UGameInstance {
    GENERATED_BODY()
public:
private:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    UCommonSession_SearchResult* RequestedSession;
    
public:
    UCommonGameInstance();

    UFUNCTION(BlueprintCallable)
    void HandleSystemMessage(FGameplayTag MessageType, FText Title, FText Message);
    
    UFUNCTION(BlueprintCallable)
    void HandlerUserInitialized(const UCommonUserInfo* UserInfo, bool bSuccess, FText Error, ECommonUserPrivilege RequestedPrivilege, ECommonUserOnlineContext OnlineContext);
    
    UFUNCTION(BlueprintCallable)
    void HandlePrivilegeChanged(const UCommonUserInfo* UserInfo, ECommonUserPrivilege Privilege, ECommonUserAvailability OldAvailability, ECommonUserAvailability NewAvailability);
    
};

