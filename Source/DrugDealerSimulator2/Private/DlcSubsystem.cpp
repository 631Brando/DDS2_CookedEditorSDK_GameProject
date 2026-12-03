#include "DlcSubsystem.h"
#include "DLCBlueprintFunctionLibrary.h"
#include "DdsDeveloperSettings.h"
#include "Engine/GameInstance.h"
#include "GameDlcEntry.h"
#include "GameFeaturesSubsystem.h"
#include "PieOrdinaryCraft.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "OnlinePlatformHelperSubsystem.h"
#endif

namespace
{
const UDataTable* GetDlcTable()
{
    const auto* Settings = UDdsDeveloperSettings::Get();
    const UDataTable* Table = Settings ? Settings->DlcDatabase.LoadSynchronous() : nullptr;
    return Table && Table->GetRowStruct() == FGameDlcEntry::StaticStruct() ? Table : nullptr;
}

TArray<FName> FindInstalledDlcRows(const UDataTable& Table, TFunctionRef<bool(int32)> IsInstalled)
{
    TArray<FName> Installed;
    Table.ForeachRow<FGameDlcEntry>(TEXT("PIE DLC availability"),
        [&Installed, &IsInstalled](const FName& Name, const FGameDlcEntry& Entry)
    {
        if (Entry.DlcSteamAppId > 0 && IsInstalled(Entry.DlcSteamAppId))
        {
            Installed.Add(Name);
        }
    });
    return Installed;
}

TArray<FName> FindActivatableDlcRows(const UDataTable& Table, const TArray<FName>& Requested, const TArray<FName>& Installed)
{
    TArray<FName> Activatable;
    for (FName Name : Requested)
    {
        const auto* Entry = Table.FindRow<FGameDlcEntry>(Name, TEXT("PIE DLC activation"), false);
        if (Entry && Installed.Contains(Name) && !Entry->bDisableActivationInEditor &&
            !Entry->DlcRelatedGameFeaturePluginNameString.IsEmpty())
        {
            Activatable.AddUnique(Name);
        }
    }
    return Activatable;
}
}

UDlcSubsystem::UDlcSubsystem() {
}

bool UDlcSubsystem::ShouldPerformDlcCheck() {
#if DDS2_PIE_STEAM_PLATFORM
    const TCHAR* CommandLine = FCommandLine::Get();
    return PieOrdinaryCraft::IsRequested() && FParse::Param(CommandLine, TEXT("DDS2PIESteamPlatform")) &&
        !FParse::Param(CommandLine, TEXT("NoSteam"));
#else
    return false;
#endif
}

TArray<FName> UDlcSubsystem::GetAvailableDlcs() {
    const UGameInstance* GameInstance = GetGameInstance();
    const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
    const UDataTable* Table = ShouldPerformDlcCheck() && World && World->WorldType == EWorldType::PIE ? GetDlcTable() : nullptr;
    return Table ? FindInstalledDlcRows(*Table, &UDLCBlueprintFunctionLibrary::BIsDlcInstalled) : TArray<FName>();
}

bool UDlcSubsystem::DoesDlcAbsenceBlockSaveGame(FName DlcRow) {
    const UDataTable* Table = !DlcRow.IsNone() ? GetDlcTable() : nullptr;
    const FGameDlcEntry* Entry = Table ? Table->FindRow<FGameDlcEntry>(DlcRow, TEXT("PIE DLC requirements"), false) : nullptr;
    return Entry && Entry->bAbsenceBlocksSaveGame;
}

void UDlcSubsystem::BP_ActivateDlcs(const TArray<FName>& DlcRowNames) {
    const UGameInstance* GameInstance = GetGameInstance();
    const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
    if (!ShouldPerformDlcCheck() || !World || World->WorldType != EWorldType::PIE || DlcRowNames.IsEmpty())
    {
        return;
    }
    const UDataTable* Table = GetDlcTable();
    if (!Table)
    {
        return;
    }
    auto& Features = UGameFeaturesSubsystem::Get();
    for (FName Name : FindActivatableDlcRows(*Table, DlcRowNames, GetAvailableDlcs()))
    {
        const auto* Entry = Table->FindRow<FGameDlcEntry>(Name, TEXT("PIE DLC activation"), false);
        FString PluginURL;
        if (Entry && Features.GetPluginURLByName(Entry->DlcRelatedGameFeaturePluginNameString, PluginURL) &&
            !Features.IsGameFeaturePluginActive(PluginURL, true))
        {
            Features.LoadAndActivateGameFeaturePlugin(PluginURL, FGameFeaturePluginLoadComplete());
        }
    }
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
namespace
{
void ProbePlatformDlc(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
        !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEIndependentStubProbe")) ||
        !FParse::Param(FCommandLine::Get(), TEXT("NoSteam")))
    {
        return;
    }
    auto* Table = NewObject<UDataTable>();
    Table->RowStruct = FGameDlcEntry::StaticStruct();
    FGameDlcEntry Entry;
    Entry.DlcRelatedGameFeaturePluginNameString = TEXT("Dds2PlatformProbe");
    Entry.DlcSteamAppId = 101;
    Table->AddRow(TEXT("Installed"), Entry);
    Entry.DlcSteamAppId = 102;
    Entry.bDisableActivationInEditor = true;
    Table->AddRow(TEXT("EditorBlocked"), Entry);
    Entry.DlcSteamAppId = 103;
    Entry.bDisableActivationInEditor = false;
    Table->AddRow(TEXT("NotInstalled"), Entry);
    Entry.DlcSteamAppId = 0;
    Table->AddRow(TEXT("NoAppId"), Entry);

    const auto Installed = FindInstalledDlcRows(*Table, [](int32 AppId) { return AppId != 103; });
    const TArray<FName> Requested = {TEXT("Installed"), TEXT("EditorBlocked"), TEXT("NotInstalled"), TEXT("Missing"), TEXT("Installed")};
    const auto Activatable = FindActivatableDlcRows(*Table, Requested, Installed);
    const bool bInstalled = Installed.Num() == 2 && Installed.Contains(TEXT("Installed")) && Installed.Contains(TEXT("EditorBlocked"));
    const bool bActivationRules = Activatable == TArray<FName>{TEXT("Installed")};
    auto* Dlc = World->GetGameInstance()->GetSubsystem<UDlcSubsystem>();
    const bool bOffline = Dlc && !Dlc->ShouldPerformDlcCheck() && Dlc->GetAvailableDlcs().IsEmpty();
    if (Dlc)
    {
        Dlc->BP_ActivateDlcs(Requested);
    }

    const auto Original = FPlatformMisc::GetNetworkConnectionStatus();
    FPlatformMisc::SetNetworkConnectionStatus(ENetworkConnectionStatus::Disabled);
    const bool bDisabled = !UOnlinePlatformHelperSubsystem::IsConnectedToNetwork();
    FPlatformMisc::SetNetworkConnectionStatus(ENetworkConnectionStatus::Local);
    const bool bLocal = !UOnlinePlatformHelperSubsystem::IsConnectedToNetwork();
    FPlatformMisc::SetNetworkConnectionStatus(ENetworkConnectionStatus::Connected);
    const bool bConnected = UOnlinePlatformHelperSubsystem::IsConnectedToNetwork();
    FPlatformMisc::SetNetworkConnectionStatus(Original);
    UE_LOG(LogTemp, Display, TEXT("DDS2_PLATFORM_PROBE installed_filter=%d activation_filter=%d offline=%d disabled=%d local_only=%d connected=%d"),
        bInstalled, bActivationRules, bOffline, bDisabled, bLocal, bConnected);
}

FAutoConsoleCommandWithWorld PlatformDlcProbeCommand(TEXT("DDS2.PIE.PlatformDlcProbe"),
    TEXT("Verify DLC selection and the local network state in the isolated offline editor."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&ProbePlatformDlc));
}
#endif


