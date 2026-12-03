#include "OnlinePlatformHelperSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "PieOrdinaryCraft.h"
#include "TimerManager.h"

namespace
{
IOnlineSubsystem* GetPieOfflineSubsystem(const UGameInstance* GameInstance)
{
    const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
    return PieOrdinaryCraft::IsRequested() && World && World->WorldType == EWorldType::PIE &&
        World->GetNetMode() == NM_Standalone ? Online::GetSubsystem(World, NULL_SUBSYSTEM) : nullptr;
}

IOnlineSessionPtr GetPieOfflineSessions(const UGameInstance* GameInstance)
{
    const IOnlineSubsystem* Subsystem = GetPieOfflineSubsystem(GameInstance);
    return Subsystem ? Subsystem->GetSessionInterface() : nullptr;
}

bool IsLanBrowserRequested()
{
    return FParse::Param(FCommandLine::Get(), TEXT("DDS2PIELanSessions"));
}

bool IsSessionBrowserRequested()
{
    return PieOrdinaryCraft::IsRequested() && (IsLanBrowserRequested() ||
        FParse::Param(FCommandLine::Get(), TEXT("DDS2PIESteamPlatform")));
}

IOnlineSubsystem* GetPieSteamSubsystem(const UWorld* World)
{
    if (!PieOrdinaryCraft::IsRequested() || !World || World->WorldType != EWorldType::PIE ||
        !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIESteamPlatform")) ||
        FParse::Param(FCommandLine::Get(), TEXT("NoSteam")))
    {
        return nullptr;
    }
    return IOnlineSubsystem::DoesInstanceExist(STEAM_SUBSYSTEM) ? IOnlineSubsystem::Get(STEAM_SUBSYSTEM) : nullptr;
}

IOnlineSessionPtr GetPieBrowseSessions(UGameInstance* Instance)
{
    const UWorld* World = Instance ? Instance->GetWorld() : nullptr;
    if (!IsSessionBrowserRequested() || !World || World->WorldType != EWorldType::PIE)
    {
        return nullptr;
    }
    if (IsLanBrowserRequested())
    {
        return Online::GetSessionInterface(World, NULL_SUBSYSTEM);
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("NoSteam")))
    {
        return nullptr;
    }
    const IOnlineSubsystemUtils* Utils = Online::GetUtils();
    const FName Identifier = Utils ? Utils->GetOnlineIdentifier(World, STEAM_SUBSYSTEM) : STEAM_SUBSYSTEM;
    const IOnlineSubsystem* Steam = IOnlineSubsystem::DoesInstanceExist(Identifier) ? IOnlineSubsystem::Get(Identifier) : nullptr;
    return Steam ? Steam->GetSessionInterface() : nullptr;
}

}

UOnlinePlatformHelperSubsystem::UOnlinePlatformHelperSubsystem() {
    this->LocalPlr = NULL;
    this->bIsJoiningSession = false;
}

void UOnlinePlatformHelperSubsystem::Deinitialize()
{
    if (UGameInstance* Instance = GetGameInstance())
    {
        Instance->GetTimerManager().ClearTimer(LoginCheckTimer);
    }
    if (BrowseSessions && SearchCompleteHandle.IsValid())
    {
        BrowseSessions->ClearOnFindSessionsCompleteDelegate_Handle(SearchCompleteHandle);
    }
    if (JoiningSessions && JoinCompleteHandle.IsValid())
    {
        JoiningSessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
    }
    SearchCompleteHandle.Reset();
    JoinCompleteHandle.Reset();
    ActiveSearch.Reset();
    BrowseSessions.Reset();
    JoiningSessions.Reset();
    bIsJoiningSession = false;
    Super::Deinitialize();
}

void UOnlinePlatformHelperSubsystem::FindAllDdsSessions() {
    if (!IsSessionBrowserRequested() || ActiveSearch)
    {
        return;
    }
    BrowseSessions = GetPieBrowseSessions(GetGameInstance());
    if (!BrowseSessions)
    {
        OnFindSessionAllSessionsComplete.Broadcast(false, {});
        return;
    }
    const TSharedRef<FOnlineSessionSearch> Search = MakeShared<FOnlineSessionSearch>();
    ActiveSearch = Search;
    Search->bIsLanQuery = IsLanBrowserRequested();
    Search->MaxSearchResults = Search->bIsLanQuery ? 128 : 10000;
    if (!Search->bIsLanQuery)
    {
        Search->QuerySettings.Set(SEARCH_PRESENCE, true, EOnlineComparisonOp::Equals);
    }
    const IOnlineSessionPtr Sessions = BrowseSessions;
    SearchCompleteHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
        FOnFindSessionsCompleteDelegate::CreateUObject(this, &ThisClass::FinishSessionSearch));
    if (!Sessions->FindSessions(0, Search) && ActiveSearch == Search)
    {
        FinishSessionSearch(false);
    }
}

void UOnlinePlatformHelperSubsystem::FinishSessionSearch(bool bSuccessful)
{
    BrowseSessions->ClearOnFindSessionsCompleteDelegate_Handle(SearchCompleteHandle);
    BrowseSessions.Reset();
    SearchCompleteHandle.Reset();
    const TSharedPtr<FOnlineSessionSearch> Search = MoveTemp(ActiveSearch);
    TArray<FBlueprintSessionResult> Results;
    if (bSuccessful && Search)
    {
        for (const FOnlineSessionSearchResult& Entry : Search->SearchResults)
        {
            if (Entry.IsValid())
            {
                Results.AddDefaulted_GetRef().OnlineResult = Entry;
            }
        }
    }
    OnFindSessionAllSessionsComplete.Broadcast(bSuccessful, Results);
}

void UOnlinePlatformHelperSubsystem::DestroySession() {
    if (!PieOrdinaryCraft::IsRequested())
    {
        return;
    }
    const IOnlineSessionPtr Sessions = GetPieOfflineSessions(GetGameInstance());
    const bool bDestroyed = bOwnsPieOfflineSession && Sessions && Sessions->GetNamedSession(NAME_GameSession) &&
        Sessions->DestroySession(NAME_GameSession);
    if (bDestroyed || !Sessions || !Sessions->GetNamedSession(NAME_GameSession))
    {
        bOwnsPieOfflineSession = false;
    }
    MultiplayerOnDestroySessionComplete.Broadcast(bDestroyed);
}

void UOnlinePlatformHelperSubsystem::DdsJoinSession(const FBlueprintSessionResult& OnlineSession) {
    if (!IsSessionBrowserRequested() || bIsJoiningSession)
    {
        return;
    }
    const IOnlineSessionPtr Sessions = GetPieBrowseSessions(GetGameInstance());
    const FOnlineSessionSearchResult& Result = OnlineSession.OnlineResult;
    const bool bLan = IsLanBrowserRequested();
    if (!Sessions || !Result.IsValid() || Result.Session.SessionSettings.bIsLANMatch != bLan ||
        Result.Session.SessionInfo->GetSessionId().GetType() != (bLan ? NULL_SUBSYSTEM : STEAM_SUBSYSTEM) ||
        Sessions->GetNamedSession(NAME_GameSession))
    {
        MultiplayerOnJoinSessionCompleteParsed.Broadcast(false);
        return;
    }
    bIsJoiningSession = true;
    JoiningSessions = Sessions;
    JoinCompleteHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
        FOnJoinSessionCompleteDelegate::CreateUObject(this, &ThisClass::FinishSessionJoin));
    const FDelegateHandle StartedJoin = JoinCompleteHandle;
    if (!Sessions->JoinSession(0, NAME_GameSession, Result) && JoinCompleteHandle == StartedJoin)
    {
        FinishSessionJoin(NAME_GameSession, EOnJoinSessionCompleteResult::UnknownError);
    }
}

void UOnlinePlatformHelperSubsystem::FinishSessionJoin(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
    if (SessionName != NAME_GameSession || !JoiningSessions)
    {
        return;
    }
    const IOnlineSessionPtr Sessions = MoveTemp(JoiningSessions);
    Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
    JoinCompleteHandle.Reset();
    bIsJoiningSession = false;
    UGameInstance* GameInstance = GetGameInstance();
    APlayerController* Controller = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr;
    FString Address;
    const bool bJoined = Result == EOnJoinSessionCompleteResult::Success;
    const bool bReady = bJoined && Controller && Sessions->GetResolvedConnectString(SessionName, Address) && !Address.IsEmpty();
    if (bReady)
    {
        Controller->ClientTravel(Address, TRAVEL_Absolute);
    }
    else if (bJoined)
    {
        Sessions->DestroySession(SessionName);
    }
    MultiplayerOnJoinSessionCompleteParsed.Broadcast(bReady);
}

void UOnlinePlatformHelperSubsystem::CreateDdsSession(FDdsUserSessionSettings UserSessionData) {
    if (!PieOrdinaryCraft::IsRequested())
    {
        return;
    }
    const IOnlineSessionPtr Sessions = GetPieOfflineSessions(GetGameInstance());
    if (!Sessions || Sessions->GetNamedSession(NAME_GameSession) || UserSessionData.bShouldAdvertise ||
        UserSessionData.bUseLAN || UserSessionData.bUsePresence || UserSessionData.bDedicatedServer ||
        UserSessionData.bUseLobbiesIfAvailable || UserSessionData.NumPublicConnections < 0 ||
        UserSessionData.NumPrivateConnections < 0)
    {
        MultiplayerOnCreateSessionComplete.Broadcast(false);
        return;
    }
    FOnlineSessionSettings Settings;
    Settings.NumPublicConnections = UserSessionData.NumPublicConnections;
    Settings.NumPrivateConnections = UserSessionData.NumPrivateConnections;
    for (const FDdsSessionPropertyKeyPair& Property : UserSessionData.ExtraSettings)
    {
        if (Property.Key.IsNone())
        {
            continue;
        }
        if (Property.bIsInt)
        {
            Settings.Set(Property.Key, Property.IntValue, EOnlineDataAdvertisementType::DontAdvertise);
        }
        else
        {
            Settings.Set(Property.Key, Property.StringValue, EOnlineDataAdvertisementType::DontAdvertise);
        }
    }
    // The NULL backend completes these non-advertised operations synchronously.
    const bool bCreated = Sessions->CreateSession(0, NAME_GameSession, Settings);
    bOwnsPieOfflineSession = bCreated;
    MultiplayerOnCreateSessionComplete.Broadcast(bCreated);
    if (bCreated && bOwnsPieOfflineSession && UserSessionData.bStartAfterCreate && Sessions->GetNamedSession(NAME_GameSession))
    {
        MultiplayerOnStartSessionComplete.Broadcast(Sessions->StartSession(NAME_GameSession));
    }
}

void UOnlinePlatformHelperSubsystem::AttemptLocalPlayerSet() {
    const UGameInstance* GameInstance = GetGameInstance();
    const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
    if (PieOrdinaryCraft::IsRequested() && World && World->WorldType == EWorldType::PIE &&
        World->GetNetMode() == NM_Standalone)
    {
        LocalPlr = GameInstance->GetFirstGamePlayer();
    }
}

void UOnlinePlatformHelperSubsystem::AttemptAutoLogin() {
    const IOnlineSubsystem* Subsystem = GetPieOfflineSubsystem(GetGameInstance());
    const IOnlineIdentityPtr Identity = Subsystem ? Subsystem->GetIdentityInterface() : nullptr;
    if (Identity && Identity->GetLoginStatus(0) == ELoginStatus::NotLoggedIn)
    {
        Identity->AutoLogin(0);
    }
}

void UOnlinePlatformHelperSubsystem::ShowProfileUI(UObject* WorldContextObject, const FUniqueNetIdRepl& Requestor, const FUniqueNetIdRepl& Requestee) {
    const UWorld* World = GEngine
        ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    const IOnlineSubsystem* Steam = GetPieSteamSubsystem(World);
    const IOnlineExternalUIPtr ExternalUI = Steam ? Steam->GetExternalUIInterface() : nullptr;
    if (ExternalUI && Requestor.IsValid() && Requestee.IsValid() &&
        Requestor->GetType() == STEAM_SUBSYSTEM && Requestee->GetType() == STEAM_SUBSYSTEM)
    {
        ExternalUI->ShowProfileUI(*Requestor, *Requestee);
    }
}

void UOnlinePlatformHelperSubsystem::SetUsingMultiplayerFeatures(bool bUsingMP) {
    UGameInstance* Instance = GetGameInstance();
    UWorld* World = Instance ? Instance->GetWorld() : nullptr;
    if (!World)
    {
        return;
    }
    if (!bUsingMP)
    {
        Instance->GetTimerManager().ClearTimer(LoginCheckTimer);
    }
    IOnlineSubsystem* Steam = GetPieSteamSubsystem(World);
    const IOnlineIdentityPtr Identity = Steam ? Steam->GetIdentityInterface() : nullptr;
    const FUniqueNetIdPtr User = Identity ? Identity->GetUniquePlayerId(0) : nullptr;
    if (!User.IsValid() || !User->IsValid())
    {
        return;
    }
    Steam->SetUsingMultiplayerFeatures(*User, bUsingMP);
    if (bUsingMP)
    {
        Instance->GetTimerManager().SetTimer(LoginCheckTimer, this, &UOnlinePlatformHelperSubsystem::CheckUserLoggedIn, 5.0f, true);
    }
}

void UOnlinePlatformHelperSubsystem::PsSubscriptionCheck() {
}

bool UOnlinePlatformHelperSubsystem::IsConnectedToNetwork() {
    return PieOrdinaryCraft::IsRequested() &&
        FPlatformMisc::GetNetworkConnectionStatus() == ENetworkConnectionStatus::Connected;
}

void UOnlinePlatformHelperSubsystem::GetSessionState(UObject* WorldContextObject, EDdsOnlineSessionState& SessionState) {
    SessionState = EDdsOnlineSessionState::NoSession;
    UWorld* World = GEngine
        ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
    IOnlineSessionPtr Sessions = GetPieBrowseSessions(GameInstance);
    if (!Sessions)
    {
        Sessions = GetPieOfflineSessions(GameInstance);
    }
    if (!Sessions)
    {
        return;
    }
    switch (Sessions->GetSessionState(NAME_GameSession))
    {
    case EOnlineSessionState::Creating:   SessionState = EDdsOnlineSessionState::Creating; break;
    case EOnlineSessionState::Pending:    SessionState = EDdsOnlineSessionState::Pending; break;
    case EOnlineSessionState::Starting:   SessionState = EDdsOnlineSessionState::Starting; break;
    case EOnlineSessionState::InProgress: SessionState = EDdsOnlineSessionState::InProgress; break;
    case EOnlineSessionState::Ending:     SessionState = EDdsOnlineSessionState::Ending; break;
    case EOnlineSessionState::Ended:      SessionState = EDdsOnlineSessionState::Ended; break;
    case EOnlineSessionState::Destroying: SessionState = EDdsOnlineSessionState::Destroying; break;
    default: break;
    }
}

void UOnlinePlatformHelperSubsystem::CheckUserLoggedIn() {
    UGameInstance* Instance = GetGameInstance();
    const UWorld* World = Instance ? Instance->GetWorld() : nullptr;
    const IOnlineSubsystem* Steam = GetPieSteamSubsystem(World);
    if (!Steam)
    {
        return;
    }
    const IOnlineIdentityPtr Identity = Steam->GetIdentityInterface();
    const FUniqueNetIdPtr User = Identity ? Identity->GetUniquePlayerId(0) : nullptr;
    if (IsConnectedToNetwork() && User.IsValid() && User->IsValid() &&
        Identity->GetLoginStatus(*User) == ELoginStatus::LoggedIn)
    {
        return;
    }
    SetUsingMultiplayerFeatures(false);
    Instance->ReturnToMainMenu();
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
namespace
{
void ProbeSteamSession(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() != 1 || !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIESteamSessionWitness")))
    {
        return;
    }
    const IOnlineSubsystem* Steam = GetPieSteamSubsystem(World);
    const IOnlineIdentityPtr Identity = Steam ? Steam->GetIdentityInterface() : nullptr;
    const FUniqueNetIdPtr User = Identity ? Identity->GetUniquePlayerId(0) : nullptr;
    if (!User.IsValid() || !User->IsValid() || Identity->GetLoginStatus(*User) != ELoginStatus::LoggedIn ||
        !UOnlinePlatformHelperSubsystem::IsConnectedToNetwork())
    {
        UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_SESSION BLOCKED: no connected Steam identity"));
        return;
    }
    UGameInstance* Instance = World->GetGameInstance();
    auto* Helper = Instance->GetSubsystem<UOnlinePlatformHelperSubsystem>();
    if (!Helper)
    {
        return;
    }
    const bool bStart = Args[0] == TEXT("start");
    Helper->SetUsingMultiplayerFeatures(bStart);
    UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_SESSION %s logged_in=1"), bStart ? TEXT("start") : TEXT("stop"));
    Instance->GetTimerManager().ListTimers();
}

FAutoConsoleCommandWithWorldAndArgs SteamSessionWitnessCommand(TEXT("DDS2.PIE.SteamSessionWitness"),
    TEXT("Inspect Steam identity and the multiplayer login timer in the isolated PIE bench."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeSteamSession));
}
#endif
