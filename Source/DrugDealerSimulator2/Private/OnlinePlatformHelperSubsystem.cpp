#include "OnlinePlatformHelperSubsystem.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/AssetRegistryState.h"
#include "DLCBlueprintFunctionLibrary.h"
#include "GameDlcEntry.h"
#include "GameFeaturesSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Interfaces/IPluginManager.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "OnlineSessionSettings.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "PieOrdinaryCraft.h"
#include "PluginDescriptor.h"
#include "ShaderCodeLibrary.h"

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

bool ResolvePieArtifactPath(const FString& Path, FString& FullPath)
{
    if (!PieOrdinaryCraft::IsRequested() || Path.IsEmpty())
    {
        return false;
    }
    FullPath = FPaths::ConvertRelativePathToFull(Path);
    return FPaths::CollapseRelativeDirectories(FullPath) &&
        (FPaths::IsUnderDirectory(FullPath, FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir())) ||
         FPaths::IsUnderDirectory(FullPath, FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir())) ||
         FPaths::IsUnderDirectory(FullPath, FPaths::ConvertRelativePathToFull(FPaths::ProjectPluginsDir())));
}

bool IsLibraryNameValid(const FString& Name)
{
    return !Name.IsEmpty() && Name == FPaths::MakeValidFileName(Name) &&
        Name != TEXT(".") && Name != TEXT("..");
}

bool IsContentOnlyPiePlugin(const FPluginDescriptor& Descriptor)
{
    return Descriptor.bCanContainContent && Descriptor.bExplicitlyLoaded &&
        Descriptor.Modules.IsEmpty() && Descriptor.Plugins.IsEmpty();
}

const FGameDlcEntry* FindPieDlcEntry(FName RowName)
{
    if (!PieOrdinaryCraft::IsRequested() || RowName.IsNone())
    {
        return nullptr;
    }
    const UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Dlc/DT_DlcList.DT_DlcList"));
    return Table && Table->GetRowStruct() == FGameDlcEntry::StaticStruct()
        ? Table->FindRow<FGameDlcEntry>(RowName, TEXT("PIE DLC metadata"), false) : nullptr;
}

FString FindLocalFeatureUrl(FName RowName, bool bActivating = false)
{
    const FGameDlcEntry* Entry = FindPieDlcEntry(RowName);
    if (!Entry || Entry->DlcRelatedGameFeaturePluginNameString.IsEmpty() ||
        (bActivating && Entry->bDisableActivationInEditor))
    {
        return {};
    }
    const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(Entry->DlcRelatedGameFeaturePluginNameString);
    FString FullPath;
    if (!Plugin || !ResolvePieArtifactPath(Plugin->GetDescriptorFileName(), FullPath) ||
        !IsContentOnlyPiePlugin(Plugin->GetDescriptor()))
    {
        return {};
    }
    return UGameFeaturesSubsystem::GetPluginURL_FileProtocol(FullPath);
}
}

UOnlinePlatformHelperSubsystem::UOnlinePlatformHelperSubsystem() {
    this->LocalPlr = NULL;
    this->bIsJoiningSession = false;
}

void UOnlinePlatformHelperSubsystem::Deinitialize()
{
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

void UOnlinePlatformHelperSubsystem::UnloadDlcRelatedGameFeaturePlugin(FName DlcEntryRowName, bool bKeepFeatureRegistered) {
    const FString Url = FindLocalFeatureUrl(DlcEntryRowName);
    if (!Url.IsEmpty())
    {
        UGameFeaturesSubsystem::Get().UnloadGameFeaturePlugin(Url, bKeepFeatureRegistered);
    }
}

void UOnlinePlatformHelperSubsystem::MountPlugin(const FString& PluginName) {
    IPluginManager& Manager = IPluginManager::Get();
    const TSharedPtr<IPlugin> Plugin = Manager.FindPlugin(PluginName);
    FString FullPath;
    if (Plugin && ResolvePieArtifactPath(Plugin->GetDescriptorFileName(), FullPath) &&
        IsContentOnlyPiePlugin(Plugin->GetDescriptor()))
    {
        Manager.MountExplicitlyLoadedPlugin(PluginName);
    }
}

bool UOnlinePlatformHelperSubsystem::LoadShaderbytecode(const FString& LibraryName, const FString& LibraryDir, bool bNative) {
    FString FullPath;
    return IsLibraryNameValid(LibraryName) && ResolvePieArtifactPath(LibraryDir, FullPath) &&
        FShaderCodeLibrary::IsEnabled() && FShaderCodeLibrary::OpenLibrary(LibraryName, FullPath);
}

void UOnlinePlatformHelperSubsystem::LoadDlcRelatedGameFeaturePlugin(FName DlcEntryRowName) {
    const FString Url = FindLocalFeatureUrl(DlcEntryRowName);
    if (!Url.IsEmpty())
    {
        UGameFeaturesSubsystem::Get().LoadGameFeaturePlugin(Url, FGameFeaturePluginLoadComplete());
    }
}

bool UOnlinePlatformHelperSubsystem::LoadAssetRegistry(const FString& LibraryName, const FString& LibraryDir) {
    FString FullPath;
    if (!IsLibraryNameValid(LibraryName) ||
        !ResolvePieArtifactPath(FPaths::Combine(LibraryDir, LibraryName + TEXT(".bin")), FullPath))
    {
        return false;
    }
    TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*FullPath));
    FAssetRegistryState State;
    if (!Reader || !State.Load(*Reader) || Reader->IsError())
    {
        return false;
    }
    FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get().AppendState(State);
    return true;
}

void UOnlinePlatformHelperSubsystem::LoadAndActivateDlcRelatedGameFeaturePlugin(FName DlcEntryRowName) {
    const FString Url = FindLocalFeatureUrl(DlcEntryRowName, true);
    if (!Url.IsEmpty())
    {
        UGameFeaturesSubsystem::Get().LoadAndActivateGameFeaturePlugin(Url, FGameFeaturePluginLoadComplete());
    }
}

void UOnlinePlatformHelperSubsystem::GetDlcRelatedGameFeaturePluginUrl(FName DlcEntryRowName, FString& DlcGameFeaturePluginUrl) {
    DlcGameFeaturePluginUrl.Reset();
    FString Name;
    GetDlcRelatedGameFeaturePluginNameString(DlcEntryRowName, Name);
    if (!Name.IsEmpty())
    {
        UGameFeaturesSubsystem::Get().GetPluginURLByName(Name, DlcGameFeaturePluginUrl);
    }
}

void UOnlinePlatformHelperSubsystem::GetDlcRelatedGameFeaturePluginNameString(FName DlcEntryRowName, FString& DlcGameFeaturePluginNameString) {
    const FGameDlcEntry* Entry = FindPieDlcEntry(DlcEntryRowName);
    DlcGameFeaturePluginNameString = Entry ? Entry->DlcRelatedGameFeaturePluginNameString : FString();
}

void UOnlinePlatformHelperSubsystem::GetDlcEntryUnlockCraftingGroups(FName DlcEntryRowName, FName& UnlockCraftingGroupName) {
    const FGameDlcEntry* Entry = FindPieDlcEntry(DlcEntryRowName);
    UnlockCraftingGroupName = Entry ? Entry->CraftingGroupUnlockName : NAME_None;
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

void UOnlinePlatformHelperSubsystem::DeactivateDlcRelatedGameFeaturePlugin(FName DlcEntryRowName) {
    const FString Url = FindLocalFeatureUrl(DlcEntryRowName);
    if (!Url.IsEmpty())
    {
        UGameFeaturesSubsystem::Get().DeactivateGameFeaturePlugin(Url);
    }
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

void UOnlinePlatformHelperSubsystem::CheckForDlcOwneship(FName DlcEntryRowName, bool& bLocalUserOwnsDlc) {
    bLocalUserOwnsDlc = false;
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("DDS2PIESteamPlatform")) ||
        FParse::Param(CommandLine, TEXT("NoSteam")))
    {
        return;
    }

    if (const FGameDlcEntry* Entry = FindPieDlcEntry(DlcEntryRowName))
    {
        bLocalUserOwnsDlc = UDLCBlueprintFunctionLibrary::BIsDlcInstalled(Entry->DlcSteamAppId);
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

bool UOnlinePlatformHelperSubsystem::AddToPluginsList(const FString& PluginFilename) {
    FString FullPath;
    FPluginDescriptor Descriptor;
    return ResolvePieArtifactPath(PluginFilename, FullPath) &&
        FPaths::GetExtension(FullPath) == TEXT("uplugin") && Descriptor.Load(FullPath, nullptr) &&
        IsContentOnlyPiePlugin(Descriptor) && IPluginManager::Get().AddToPluginsList(FullPath);
}


