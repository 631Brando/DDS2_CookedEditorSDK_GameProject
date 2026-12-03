#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS && DDS2_PIE_STEAM_PLATFORM
#include "DlcSubsystem.h"
#include "DLCBlueprintFunctionLibrary.h"
#include "DdsDeveloperSettings.h"
#include "Engine/GameInstance.h"
#include "GameDlcEntry.h"
#include "GameFeatureTypes.h"
#include "GameFeaturesSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Misc/FileHelper.h"
#include "OnlinePlatformHelperSubsystem.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "PieOrdinaryCraft.h"
#include "Windows/WindowsHWrapper.h"

THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
THIRD_PARTY_INCLUDES_END

namespace
{
struct FDlcWitnessRow
{
    FName Name;
    FString PluginURL;
    bool bInstalled = false;
    bool bDisabledInEditor = false;
};

TArray<FDlcWitnessRow> Rows;
TWeakObjectPtr<UWorld> WitnessWorld;
bool bActivationRequested = false;
double Deadline = 0.0;

void Finish(const TCHAR* Result)
{
    const FString Path = FPlatformMisc::GetEnvironmentVariable(TEXT("DDS2_INTERACTIVE_STEAM_DLC"));
    if (!Path.IsEmpty())
    {
        FFileHelper::SaveStringToFile(Result, *Path);
    }
    UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_DLC_RESULT %s"), Result);
    Rows.Reset();
    WitnessWorld.Reset();
}

void ProbeSteamDlc(const TArray<FString>& Args, UWorld* World)
{
    if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
        Args.Num() != 1 || !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIESteamDlcWitness")))
    {
        return;
    }
    auto* Dlc = World->GetGameInstance()->GetSubsystem<UDlcSubsystem>();
    auto* Settings = UDdsDeveloperSettings::Get();
    if (!Dlc || !Settings)
    {
        Finish(TEXT("BLOCKED: DLC subsystem or settings missing"));
        return;
    }
    UDataTable* Table = Settings->DlcDatabase.LoadSynchronous();
    if (!Table)
    {
        Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Dlc/DT_DlcList.DT_DlcList"));
    }
    if (!Table || Table->GetRowStruct() != FGameDlcEntry::StaticStruct())
    {
        Finish(TEXT("BLOCKED: public DLC table unavailable"));
        return;
    }
    TGuardValue<TSoftObjectPtr<UDataTable>> Scope(Settings->DlcDatabase, TSoftObjectPtr<UDataTable>(Table));
    auto& Features = UGameFeaturesSubsystem::Get();
    if (Args[0] == TEXT("start"))
    {
        for (FName Name : Table->GetRowNames())
        {
            const auto* Entry = Table->FindRow<FGameDlcEntry>(Name, TEXT("Steam DLC witness"), false);
            if (Entry && Entry->DlcSteamAppId > 0)
            {
                UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_DLC_TABLE row=%s id=%d plugin=%s editor_disabled=%d"),
                    *Name.ToString(), Entry->DlcSteamAppId, *Entry->DlcRelatedGameFeaturePluginNameString,
                    Entry->bDisableActivationInEditor);
            }
        }
        if (!Dlc->ShouldPerformDlcCheck() || !::GetModuleHandleW(L"steam_api64.dll") ||
            SteamAPI_GetHSteamUser() == 0 || !SteamUser() || !SteamUser()->BLoggedOn() ||
            !SteamUtils() || SteamUtils()->GetAppID() != 1708850 || !SteamApps())
        {
            Finish(TEXT("BLOCKED: DDS2 Steam client context not active"));
            return;
        }
        Rows.Reset();
        WitnessWorld = World;
        bActivationRequested = false;
        const auto Available = Dlc->GetAvailableDlcs();
        bool bAvailabilityMatches = true;
        for (FName Name : Table->GetRowNames())
        {
            const auto* Entry = Table->FindRow<FGameDlcEntry>(Name, TEXT("Steam DLC witness"), false);
            if (!Entry || Entry->DlcSteamAppId <= 0 ||
                (Entry->DlcRelatedGameFeaturePluginNameString != TEXT("ChristmasDlc") &&
                 Entry->DlcRelatedGameFeaturePluginNameString != TEXT("DDS2Casino")))
            {
                continue;
            }
            const AppId_t AppId = static_cast<AppId_t>(Entry->DlcSteamAppId);
            FDlcWitnessRow& Row = Rows.AddDefaulted_GetRef();
            Row.Name = Name;
            Row.bInstalled = SteamApps()->BIsDlcInstalled(AppId);
            Row.bDisabledInEditor = Entry->bDisableActivationInEditor;
            const bool bRegistered = Features.GetPluginURLByName(Entry->DlcRelatedGameFeaturePluginNameString, Row.PluginURL);
            UE_LOG(LogTemp, Display,
                TEXT("DDS2_STEAM_DLC row=%s id=%u plugin=%s owned=%d installed=%d listed=%d registered=%d active_before=%d editor_disabled=%d"),
                *Name.ToString(), AppId, *Entry->DlcRelatedGameFeaturePluginNameString, SteamApps()->BIsSubscribedApp(AppId),
                Row.bInstalled, Available.Contains(Name), bRegistered,
                bRegistered && Features.IsGameFeaturePluginActive(Row.PluginURL, true), Entry->bDisableActivationInEditor);
            bAvailabilityMatches &= Available.Contains(Name) == Row.bInstalled;
        }
        if (Rows.Num() != 2 || Rows[0].bInstalled == Rows[1].bInstalled)
        {
            Finish(TEXT("BLOCKED: expected exactly one installed DLC and one absent DLC"));
            return;
        }
        if (!bAvailabilityMatches)
        {
            Finish(TEXT("FAIL: SDK DLC availability differs from Steam"));
            return;
        }
        if (Rows[0].PluginURL.IsEmpty() || Rows[1].PluginURL.IsEmpty())
        {
            Finish(TEXT("BLOCKED: one or more Game Features are not registered"));
            return;
        }
        for (const FDlcWitnessRow& Row : Rows)
        {
            if (!Row.PluginURL.IsEmpty() && Features.IsGameFeaturePluginActive(Row.PluginURL, true))
            {
                Features.DeactivateGameFeaturePlugin(Row.PluginURL, FGameFeaturePluginDeactivateComplete());
            }
        }
        Deadline = FPlatformTime::Seconds() + 35.0;
        return;
    }
    if (Args[0] != TEXT("poll") || WitnessWorld.Get() != World || Rows.Num() != 2)
    {
        return;
    }
    const auto IsActive = [&Features](const FDlcWitnessRow& Row)
    {
        return !Row.PluginURL.IsEmpty() && Features.IsGameFeaturePluginActive(Row.PluginURL);
    };
    if (!bActivationRequested)
    {
        const auto IsInactive = [&Features](const FDlcWitnessRow& Row)
        {
            return Row.PluginURL.IsEmpty() || Features.GetPluginState(Row.PluginURL) <= EGameFeaturePluginState::Loaded;
        };
        if (IsInactive(Rows[0]) && IsInactive(Rows[1]))
        {
            UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_DLC baseline installed_active=0 absent_active=0; request both rows"));
            Dlc->BP_ActivateDlcs({Rows[0].Name, Rows[1].Name});
            bActivationRequested = true;
            Deadline = FPlatformTime::Seconds() + 35.0;
        }
        else if (FPlatformTime::Seconds() >= Deadline)
        {
            Finish(TEXT("BLOCKED: could not establish inactive baseline"));
        }
        return;
    }
    const auto& Installed = Rows[0].bInstalled ? Rows[0] : Rows[1];
    const auto& Absent = Rows[0].bInstalled ? Rows[1] : Rows[0];
    if (IsActive(Absent))
    {
        Finish(TEXT("FAIL: absent DLC activated"));
    }
    else if (Installed.bDisabledInEditor && IsActive(Installed))
    {
        Finish(TEXT("FAIL: installed DLC activated despite its editor restriction"));
    }
    else if (FPlatformTime::Seconds() >= Deadline)
    {
        if (Installed.bDisabledInEditor)
        {
            Finish(TEXT("PASS: Steam availability matches; editor restriction respected; absent DLC inactive"));
        }
        else
        {
            Finish(IsActive(Installed) ? TEXT("PASS: installed DLC active; absent DLC inactive") :
                TEXT("FAIL: installed DLC did not activate"));
        }
    }
}

FAutoConsoleCommandWithWorldAndArgs Command(TEXT("DDS2.PIE.SteamDlcWitness"),
    TEXT("Validate Steam DLC availability and activation in the isolated editor."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeSteamDlc));

struct FSteamOverlayWitness
{
    CCallbackManual<FSteamOverlayWitness, GameOverlayActivated_t> Callback;
    bool bOpened = false;

    void OnOverlayChanged(GameOverlayActivated_t* Event)
    {
        bOpened |= Event->m_bActive != 0;
        UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_FINAL overlay_callback active=%d"), Event->m_bActive);
    }
};

FSteamOverlayWitness OverlayWitness;

void ProbeSteamFinal(const TArray<FString>& Args, UWorld* World)
{
    if (Args.Num() != 1 || !World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
        !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIESteamFinalWitness")))
    {
        return;
    }
    IOnlineSubsystem* Steam = IOnlineSubsystem::DoesInstanceExist(STEAM_SUBSYSTEM) ? IOnlineSubsystem::Get(STEAM_SUBSYSTEM) : nullptr;
    const IOnlineIdentityPtr Identity = Steam ? Steam->GetIdentityInterface() : nullptr;
    const FUniqueNetIdPtr User = Identity ? Identity->GetUniquePlayerId(0) : nullptr;
    UGameInstance* Instance = World->GetGameInstance();
    auto* Helper = Instance ? Instance->GetSubsystem<UOnlinePlatformHelperSubsystem>() : nullptr;
    if (!Helper || !User.IsValid() || !User->IsValid() || Identity->GetLoginStatus(*User) != ELoginStatus::LoggedIn ||
        !SteamUtils() || SteamUtils()->GetAppID() != 1708850 || !SteamApps())
    {
        UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_FINAL BLOCKED: DDS2 Steam identity unavailable"));
        return;
    }
    if (Args[0] == TEXT("start"))
    {
        const auto* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Dlc/DT_DlcList.DT_DlcList"));
        if (Table && Table->GetRowStruct() == FGameDlcEntry::StaticStruct())
        {
            Table->ForeachRow<FGameDlcEntry>(TEXT("PIE Steam allowed DLC"), [](const FName& Name, const FGameDlcEntry& Entry)
            {
                if (Entry.DlcSteamAppId > 0 && !Entry.bDisableActivationInEditor)
                {
                    FString Url;
                    const bool bRegistered = UGameFeaturesSubsystem::Get().GetPluginURLByName(Entry.DlcRelatedGameFeaturePluginNameString, Url);
                    UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_FINAL allowed_dlc=%s id=%d owned=%d installed=%d registered=%d"),
                        *Name.ToString(), Entry.DlcSteamAppId, SteamApps()->BIsSubscribedApp(Entry.DlcSteamAppId),
                        SteamApps()->BIsDlcInstalled(Entry.DlcSteamAppId), bRegistered);
                }
            });
        }
        OverlayWitness.bOpened = false;
        OverlayWitness.Callback.Register(&OverlayWitness, &FSteamOverlayWitness::OnOverlayChanged);
        UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_FINAL profile_request overlay_enabled=%d"), SteamUtils()->IsOverlayEnabled());
        const FUniqueNetIdRepl PlayerId(User);
        Helper->ShowProfileUI(World, PlayerId, PlayerId);
    }
    else if (Args[0] == TEXT("loss"))
    {
        OverlayWitness.Callback.Unregister();
        UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_FINAL profile_opened=%d"), OverlayWitness.bOpened);
        Helper->SetUsingMultiplayerFeatures(true);
        const auto Original = FPlatformMisc::GetNetworkConnectionStatus();
        FPlatformMisc::SetNetworkConnectionStatus(ENetworkConnectionStatus::Disabled);
        UE_LOG(LogTemp, Display, TEXT("DDS2_STEAM_FINAL synthetic_network_loss connected=%d"), Helper->IsConnectedToNetwork());
        Helper->CheckUserLoggedIn();
        FPlatformMisc::SetNetworkConnectionStatus(Original);
    }
}

FAutoConsoleCommandWithWorldAndArgs FinalCommand(TEXT("DDS2.PIE.SteamFinalWitness"),
    TEXT("Observe the Steam overlay, available editor DLCs and a local network-loss transition."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeSteamFinal));
}
#endif
