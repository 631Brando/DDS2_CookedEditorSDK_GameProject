#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=GameInstanceSubsystem -FallbackName=GameInstanceSubsystem
#include "GameFramework/OnlineReplStructs.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=UniqueNetIdRepl -FallbackName=UniqueNetIdRepl
#include "FindSessionsCallbackProxy.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=OnlineSubsystemUtils -ObjectName=BlueprintSessionResult -FallbackName=BlueprintSessionResult
#include "Interfaces/OnlineSessionInterface.h"
#include "DdsUserSessionSettings.h"
#include "EDdsOnlineSessionState.h"
#include "MultiplayerOnCreateSessionCompleteDelegate.h"
#include "MultiplayerOnDestroySessionCompleteDelegate.h"
#include "MultiplayerOnJoinSessionCompleteParsedDelegate.h"
#include "MultiplayerOnStartSessionCompleteDelegate.h"
#include "OnFindSessionAllSessionsCompleteDelegate.h"
#include "OnlinePlatformHelperSubsystem.generated.h"

class ULocalPlayer;
class UObject;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UOnlinePlatformHelperSubsystem : public UGameInstanceSubsystem {
    GENERATED_BODY()
public:
private:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    ULocalPlayer* LocalPlr;

    // Native-only standalone-PIE session state (PR #4). Not reflected, so it never touches the
    // cooked class layout.
    bool bOwnsPieOfflineSession = false;
    IOnlineSessionPtr BrowseSessions;
    TSharedPtr<FOnlineSessionSearch> ActiveSearch;
    FDelegateHandle SearchCompleteHandle;
    IOnlineSessionPtr JoiningSessions;
    FDelegateHandle JoinCompleteHandle;
    FTimerHandle LoginCheckTimer;

    void FinishSessionSearch(bool bSuccessful);
    void FinishSessionJoin(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
    
public:
    UPROPERTY(BlueprintAssignable, BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FMultiplayerOnCreateSessionComplete MultiplayerOnCreateSessionComplete;
    
    UPROPERTY(BlueprintAssignable, BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FMultiplayerOnStartSessionComplete MultiplayerOnStartSessionComplete;
    
    UPROPERTY(BlueprintAssignable, BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FMultiplayerOnJoinSessionCompleteParsed MultiplayerOnJoinSessionCompleteParsed;
    
    UPROPERTY(BlueprintAssignable, BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FOnFindSessionAllSessionsComplete OnFindSessionAllSessionsComplete;
    
    UPROPERTY(BlueprintAssignable, BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FMultiplayerOnDestroySessionComplete MultiplayerOnDestroySessionComplete;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FName OnCreateSessionTravelLevelName;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bIsJoiningSession;
    
    UOnlinePlatformHelperSubsystem();
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, meta=(WorldContext="WorldContextObject"))
    void ShowProfileUI(UObject* WorldContextObject, const FUniqueNetIdRepl& Requestor, const FUniqueNetIdRepl& Requestee);
    
    UFUNCTION(BlueprintCallable)
    void SetUsingMultiplayerFeatures(bool bUsingMP);
    
    UFUNCTION(BlueprintCallable)
    void PsSubscriptionCheck();
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool IsConnectedToNetwork();
    
    UFUNCTION(BlueprintCallable, meta=(WorldContext="WorldContextObject"))
    static void GetSessionState(UObject* WorldContextObject, EDdsOnlineSessionState& SessionState);
    
    UFUNCTION(BlueprintCallable)
    void FindAllDdsSessions();
    
    UFUNCTION(BlueprintCallable)
    void DestroySession();
    
    UFUNCTION(BlueprintCallable)
    void DdsJoinSession(const FBlueprintSessionResult& OnlineSession);
    
    UFUNCTION(BlueprintCallable)
    void CreateDdsSession(FDdsUserSessionSettings UserSessionData);
    
    UFUNCTION(BlueprintCallable)
    void CheckUserLoggedIn();
    
    UFUNCTION(BlueprintCallable)
    void AttemptLocalPlayerSet();
    
    UFUNCTION(BlueprintCallable)
    void AttemptAutoLogin();
    
};

