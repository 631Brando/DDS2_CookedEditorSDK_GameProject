#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "BlueprintCPPHelperLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "CartelManagerComponent.h"
#include "CommonSession_HostSessionRequest.h"
#include "Components/Button.h"
#include "Components/MenuAnchor.h"
#include "Components/PanelWidget.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "CustomBody.h"
#include "CustomTileView.h"
#include "DDSUserFacingExperience.h"
#include "DdsDeveloperSettings.h"
#include "DdsNavigationButton.h"
#include "DlcSubsystem.h"
#include "DrugDealerSimulator2GameModeBase.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/SlateUser.h"
#include "Framework/Application/SlateApplication.h"
#include "GameDlcEntry.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "HintBrowsingLibrary.h"
#include "HideoutEquipmentData.h"
#include "HeldItemPreviewSubsystem.h"
#include "Interfaces/OnlineIdentityInterface.h"
#include "Internationalization/StringTableCore.h"
#include "Internationalization/StringTableRegistry.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "ItemData.h"
#include "OnlinePlatformHelperSubsystem.h"
#include "OnlineSubsystemNames.h"
#include "OnlineSubsystemUtils.h"
#include "PieOrdinaryCraft.h"
#include "RamaSaveComponent.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
#include "UserInterfaceLibrary.h"

namespace
{
void ProbeSaveCollections(UWorld* World)
{
    auto* Mode = World ? World->GetAuthGameMode<ADrugDealerSimulator2GameModeBase>() : nullptr;
    if (!PieOrdinaryCraft::IsEnabled(Mode) || !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIESaveWitness")))
    {
        return;
    }
    auto* Rama = Mode->FindComponentByClass<URamaSaveComponent>();
    auto* Cartel = Mode->FindComponentByClass<UCartelManagerComponent>();
    auto* Settings = UDdsDeveloperSettings::Get();
    if (!Rama || !Cartel || !Settings)
    {
        UE_LOG(LogTemp, Warning, TEXT("DDS2_SAVE_CALLBACK ready=0 rama=%d cartel=%d"), Rama != nullptr, Cartel != nullptr);
        return;
    }

    const FName Valid(TEXT("DDS2-SAVE-VALID"));
    const FName Missing(TEXT("DDS2-SAVE-MISSING"));
    auto* Equipment = NewObject<UDataTable>();
    Equipment->RowStruct = FHideoutEquipmentData::StaticStruct();
    Equipment->AddRow(Valid, FHideoutEquipmentData());
    auto* Items = NewObject<UDataTable>();
    Items->RowStruct = FItemData::StaticStruct();
    Items->AddRow(Valid, FItemData());
    const FGuid KeepGuid = FGuid::NewGuid();
    const FGuid DropGuid = FGuid::NewGuid();
    FInventoryObjectData Keep;
    Keep.StackGuid = KeepGuid;
    Keep.ItemId = Valid;
    Keep.CurStack = 1;
    Keep.CurHealth = 42.f;
    FInventoryObjectData Drop = Keep;
    Drop.StackGuid = DropGuid;
    Drop.ItemId = Missing;
    TGuardValue<UDataTable*> EquipTable(Cartel->EquipmentDatabase, Equipment);
    TGuardValue<TSoftObjectPtr<UDataTable>> ItemTable(Settings->ItemDatabase, TSoftObjectPtr<UDataTable>(Items));
    TGuardValue<TMap<FName, int32>> EquipmentState(Cartel->EquipmentCollection, {{Valid, 3}, {Missing, 2}});
    TGuardValue<TMap<FGuid, FInventoryObjectData>> ClothesState(Cartel->ClothesCollectionCartel, {{KeepGuid, Keep}, {DropGuid, Drop}});
    TGuardValue<TMap<FGuid, FString>> PrivateState(Cartel->ClothesPrivateAssigns, {{KeepGuid, TEXT("fixture")}, {DropGuid, TEXT("fixture")}});
    TGuardValue<bool> Preserve(Settings->bPreserveInvalidHideoutEquipment, true);

    Rama->RamaSaveEvent_ActorFullyLoaded.Broadcast(Rama, World->GetOutermost()->GetName());
    const bool bKeepEquipmentBySetting = Cartel->EquipmentCollection.FindRef(Missing) == 2;
    const bool bPrunedClothes = !Cartel->ClothesCollectionCartel.Contains(DropGuid) &&
        !Cartel->ClothesPrivateAssigns.Contains(DropGuid);
    Settings->bPreserveInvalidHideoutEquipment = false;
    Rama->RamaSaveEvent_ActorFullyLoaded.Broadcast(Rama, World->GetOutermost()->GetName());
    const bool bPrunedEquipment = !Cartel->EquipmentCollection.Contains(Missing);
    Rama->RamaSaveEvent_ActorFullyLoaded.Broadcast(Rama, World->GetOutermost()->GetName());
    const auto* Kept = Cartel->ClothesCollectionCartel.Find(KeepGuid);
    const bool bKeptValid = Cartel->EquipmentCollection.Num() == 1 && Cartel->EquipmentCollection.FindRef(Valid) == 3 &&
        Cartel->ClothesCollectionCartel.Num() == 1 && Kept && Kept->CurHealth == 42.f &&
        Cartel->ClothesPrivateAssigns.FindRef(KeepGuid) == TEXT("fixture");
    UE_LOG(LogTemp, Display, TEXT("DDS2_SAVE_CALLBACK ready=1 preserve=%d pruned_clothes=%d pruned_equipment=%d valid_kept=%d"),
        bKeepEquipmentBySetting, bPrunedClothes, bPrunedEquipment, bKeptValid);
}

FAutoConsoleCommandWithWorld SaveCollectionCommand(TEXT("DDS2.PIE.SaveCollectionProbe"),
    TEXT("Exercise the real game mode's Rama delegate over disposable collection records."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&ProbeSaveCollections));

template<class Result>
Result CallBlueprintHelper(FName Name, std::initializer_list<TPair<FName, const void*>> Inputs)
{
    auto* Library = GetMutableDefault<UBlueprintCPPHelperLibrary>();
    UFunction* Function = Library->FindFunction(Name);
    if (!Function || !Function->GetReturnProperty())
    {
        return {};
    }
    FStructOnScope Params(Function);
    for (const auto& Input : Inputs)
    {
        const FProperty* Property = FindFProperty<FProperty>(Function, Input.Key);
        if (!Property || !Property->HasAnyPropertyFlags(CPF_Parm))
        {
            return {};
        }
        Property->CopyCompleteValue(Property->ContainerPtrToValuePtr<void>(Params.GetStructMemory()), Input.Value);
    }
    Library->ProcessEvent(Function, Params.GetStructMemory());
    Result Return{};
    const FProperty* Property = Function->GetReturnProperty();
    Property->CopyCompleteValue(&Return, Property->ContainerPtrToValuePtr<void>(Params.GetStructMemory()));
    return Return;
}

void ProbeBlueprintHelpers(UWorld& World)
{
    auto& Registry = FStringTableRegistry::Get();
    const FName TableID(TEXT("DDS2SdkIndependentPieProbe"));
    const FName MissingTable = NAME_None;
    const FString Key(TEXT("ProbeText"));
    const FString Expected(TEXT("DDS2 PIE witness"));
    const FStringTableRef Texts = FStringTable::NewStringTable();
    Texts->SetSourceString(FTextKey(Key), Expected);
    Registry.RegisterStringTable(TableID, Texts);
    const bool bText = CallBlueprintHelper<FText>(TEXT("GetTextFromStringTable"), {
        {TEXT("TableId"), &TableID}, {TEXT("Key"), &Key}}).ToString() == Expected;
    const bool bMissing = CallBlueprintHelper<FText>(TEXT("GetTextFromStringTable"), {
        {TEXT("TableId"), &MissingTable}, {TEXT("Key"), &Key}}).IsEmpty();
    Registry.UnregisterStringTable(TableID);

    const IOnlineSubsystem* Subsystem = Online::GetSubsystem(&World, NULL_SUBSYSTEM);
    const IOnlineIdentityPtr Identity = Subsystem ? Subsystem->GetIdentityInterface() : nullptr;
    const FUniqueNetIdPtr UniqueId = Identity ? Identity->GetUniquePlayerId(0) : nullptr;
    const FUniqueNetIdRepl Id(UniqueId);
    const FUniqueNetIdRepl InvalidId;
    const bool bAccepted = CallBlueprintHelper<bool>(TEXT("IsValidUniqueNetIdRepl"), {{TEXT("UniqueNetId"), &Id}});
    const bool bInvalidRejected = !CallBlueprintHelper<bool>(TEXT("IsValidUniqueNetIdRepl"),
        {{TEXT("UniqueNetId"), &InvalidId}});
    const auto BlueprintId = CallBlueprintHelper<FBPUniqueNetId>(TEXT("Conv_UniqueNetIdReplToBPUniqueNetId"),
        {{TEXT("UniqueNetId"), &Id}});
    const auto Restored = CallBlueprintHelper<FUniqueNetIdRepl>(TEXT("Conv_BPUniqueNetIdToUniqueNetIdRepl"),
        {{TEXT("BPUniqueNetId"), &BlueprintId}});
    const bool bRoundTrip = Id.IsValid() && Restored.IsValid() && Restored == Id;
    UE_LOG(LogTemp, Display, TEXT("DDS2_HELPER_PROBE text=%d missing=%d identity_available=%d accepted=%d invalid_refused=%d roundtrip=%d"),
        bText, bMissing, Id.IsValid(), bAccepted, bInvalidRejected, bRoundTrip);
}

void ProbeBody(UWorld& World)
{
    ACustomBody* Body = World.SpawnActor<ACustomBody>();
    if (!Body)
    {
        UE_LOG(LogTemp, Warning, TEXT("DDS2_BODY_PROBE prepared=0"));
        return;
    }
    const bool bGetters = Body->GetBodyBackpack() == Body->BodyBackpack && Body->GetBodyBottom() == Body->BodyBottom &&
        Body->GetBodyFacialHair() == Body->BodyFacialHair && Body->GetBodyHat() == Body->BodyHat &&
        Body->GetBodyHead() == Body->BodyHead && Body->GetBodyShoes() == Body->BodyShoes &&
        Body->GetBodySpecial() == Body->BodySpecial && Body->GetBodyTop() == Body->BodyTop;
    const auto ExpectedMode = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    Body->SetVisibilityBasedAnimTickOption(ExpectedMode);
    bool bTickMode = true;
    for (auto* Part : {Body->BodyBackpack, Body->BodyBottom, Body->BodyFacialHair, Body->BodyHat, Body->BodyHead,
            Body->BodyShoes, Body->BodySpecial, Body->BodyTop})
    {
        bTickMode &= Part && Part->VisibilityBasedAnimTickOption == ExpectedMode;
    }
    const bool bNoLeader = Body->GetBodyPoseLeader() == nullptr;
    Body->BodyHat->SetLeaderPoseComponent(Body->BodyTop);
    const bool bConfiguredLeader = Body->GetBodyPoseLeader() == Body->BodyTop;
    Body->BodyShoes->SetLeaderPoseComponent(Body->BodyBottom);
    const bool bAmbiguousLeader = Body->GetBodyPoseLeader() == nullptr;
    UE_LOG(LogTemp, Display, TEXT("DDS2_BODY_PROBE prepared=1 getters=%d tick_mode=%d no_leader=%d configured_leader=%d ambiguous_refused=%d"),
        bGetters, bTickMode, bNoLeader, bConfiguredLeader, bAmbiguousLeader);
    Body->Destroy();
}

void ProbeOfflineSession(UWorld& World)
{
    auto* Experience = NewObject<UDDSUserFacingExperience>();
    const bool bInvalidMap = Experience->CreateHostingRequest() == nullptr;
    Experience->MapID = FPrimaryAssetId(FPrimaryAssetType(TEXT("Map")), FName(TEXT("IslaSombra")));
    Experience->MaxPlayerCount = 2;
    const auto* Request = Experience->CreateHostingRequest();
    const bool bRequest = Request && Request->MapID == Experience->MapID &&
        Request->MaxPlayerCount == 2 && Request->OnlineMode == ECommonSessionOnlineMode::Offline && !Request->bUseLobbies;
    UGameInstance* Game = World.GetGameInstance();
    auto* Session = Game ? Game->GetSubsystem<UOnlinePlatformHelperSubsystem>() : nullptr;
    EDdsOnlineSessionState Before;
    UOnlinePlatformHelperSubsystem::GetSessionState(&World, Before);
    bool bStarted = false;
    bool bDestroyed = false;
    if (Session && Before == EDdsOnlineSessionState::NoSession)
    {
        FDdsUserSessionSettings Settings;
        Settings.NumPrivateConnections = 2;
        Settings.bStartAfterCreate = true;
        Session->CreateDdsSession(Settings);
        EDdsOnlineSessionState During;
        UOnlinePlatformHelperSubsystem::GetSessionState(&World, During);
        bStarted = During == EDdsOnlineSessionState::InProgress;
        Session->DestroySession();
        EDdsOnlineSessionState After;
        UOnlinePlatformHelperSubsystem::GetSessionState(&World, After);
        bDestroyed = After == EDdsOnlineSessionState::NoSession;
    }
    UE_LOG(LogTemp, Display, TEXT("DDS2_SESSION_PROBE invalid_map_refused=%d offline_request=%d no_session_initial=%d started=%d destroyed=%d"),
        bInvalidMap, bRequest, Before == EDdsOnlineSessionState::NoSession, bStarted, bDestroyed);
}

void ProbeSettings()
{
    auto* Settings = UDdsDeveloperSettings::Get();
    if (!Settings)
    {
        UE_LOG(LogTemp, Warning, TEXT("DDS2_SETTINGS_PROBE prepared=0"));
        return;
    }
    auto* Table = NewObject<UDataTable>();
    Table->RowStruct = FGameDlcEntry::StaticStruct();
    FGameDlcEntry Required;
    Required.bAbsenceBlocksSaveGame = true;
    Table->AddRow(TEXT("Required"), Required);
    FGameDlcEntry Optional;
    Optional.bAbsenceBlocksSaveGame = false;
    Table->AddRow(TEXT("Optional"), Optional);
    TGuardValue<TSoftObjectPtr<UDataTable>> Guard(Settings->DlcDatabase, TSoftObjectPtr<UDataTable>(Table));
    const bool bRequired = UDlcSubsystem::DoesDlcAbsenceBlockSaveGame(TEXT("Required"));
    const bool bOptional = !UDlcSubsystem::DoesDlcAbsenceBlockSaveGame(TEXT("Optional"));
    const bool bUnknown = !UDlcSubsystem::DoesDlcAbsenceBlockSaveGame(TEXT("Missing"));
    UE_LOG(LogTemp, Display, TEXT("DDS2_SETTINGS_PROBE prepared=1 required=%d optional=%d unknown=%d"), bRequired, bOptional, bUnknown);
}

void RunIndependentProbe(UWorld* World)
{
    if (!PieOrdinaryCraft::IsRequested() || !World || World->WorldType != EWorldType::PIE ||
        World->GetNetMode() != NM_Standalone || !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEIndependentStubProbe")))
    {
        return;
    }
    ProbeBlueprintHelpers(*World);
    ProbeBody(*World);
    ProbeOfflineSession(*World);
    ProbeSettings();
}

FAutoConsoleCommandWithWorld IndependentCommand(TEXT("DDS2.PIE.IndependentProbe"),
    TEXT("Qualify the local body, session, settings and Blueprint helpers in the test PIE."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&RunIndependentProbe));

void ProbeHeldInput(const TArray<FString>& Args, UWorld* World)
{
    static TWeakObjectPtr<UInputMappingContext> Context;
    static TWeakObjectPtr<UInputAction> Action;
    const FKey ProbeKey = EKeys::F9;
    const FKey OtherKey = EKeys::F8;
    APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
    ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
    if (!Player || Args.Num() != 1 || !PieOrdinaryCraft::IsRequested() || World->WorldType != EWorldType::PIE ||
        World->GetNetMode() != NM_Standalone || !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEIndependentStubProbe")))
    {
        return;
    }
    auto* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
    if (!Input)
    {
        return;
    }
    FModifyContextOptions Options;
    Options.bForceImmediately = true;
    if (Args[0] == TEXT("press"))
    {
        Action = NewObject<UInputAction>(PC);
        Context = NewObject<UInputMappingContext>(PC);
        Context->MapKey(Action.Get(), ProbeKey);
        Input->AddMappingContext(Context.Get(), 1000, Options);
        const auto Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(Player->GetPlatformUserId());
        PC->InputKey(FInputKeyParams(ProbeKey, IE_Pressed, 1., false, Device));
        PC->InputKey(FInputKeyParams(OtherKey, IE_Pressed, 1., false, Device));
    }
    else if (Context.IsValid() && Action.IsValid() && Args[0] == TEXT("release"))
    {
        const bool bHeld = UUserInterfaceLibrary::IsAnyKeyHeldForAction(PC, Action.Get(), false);
        const bool bWrongFamily = !UUserInterfaceLibrary::IsAnyKeyHeldForAction(PC, Action.Get(), true);
        UUserInterfaceLibrary::ReleasePlayerInputKey(PC, ProbeKey);
        UE_LOG(LogTemp, Display, TEXT("DDS2_HELD_INPUT_PROBE held=%d gamepad_only_refused=%d"), bHeld, bWrongFamily);
    }
    else if (Context.IsValid() && Action.IsValid() && Args[0] == TEXT("verify"))
    {
        const bool bReleased = !UUserInterfaceLibrary::IsAnyKeyHeldForAction(PC, Action.Get(), false);
        const bool bOtherHeld = PC->IsInputKeyDown(OtherKey);
        UUserInterfaceLibrary::ReleasePlayerInputKey(PC, OtherKey);
        Input->RemoveMappingContext(Context.Get(), Options);
        Context.Reset();
        Action.Reset();
        UE_LOG(LogTemp, Display, TEXT("DDS2_HELD_INPUT_PROBE released=%d unrelated_key_held=%d"), bReleased, bOtherHeld);
    }
}

FAutoConsoleCommandWithWorldAndArgs HeldInputCommand(TEXT("DDS2.PIE.HeldInputProbe"),
    TEXT("Check one held action and targeted key release in the test PIE."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeHeldInput));

void ProbeClick(const TArray<FString>& Args, UWorld* World)
{
    static TWeakObjectPtr<UButton> TestButton;
    if (Args.Num() != 2 || !World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
        !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEIndependentStubProbe")))
    {
        return;
    }
    UUserWidget* Anchor = FindObject<UUserWidget>(nullptr, *Args[0]);
    if (!Anchor || Anchor->GetWorld() != World || !Anchor->GetOwningLocalPlayer())
    {
        return;
    }
    if (Args[1] == TEXT("prepare"))
    {
        UWidget* Focusable = UUserInterfaceLibrary::FindFirstFocusableDescendant(Anchor);
        UPanelWidget* Panel = Focusable ? Focusable->GetParent() : nullptr;
        while (Panel && !Panel->CanAddMoreChildren())
        {
            Panel = Panel->GetParent();
        }
        if (!Panel)
        {
            Panel = Cast<UPanelWidget>(Anchor->GetRootWidget());
        }
        if (!Panel || !Panel->CanAddMoreChildren())
        {
            UE_LOG(LogTemp, Warning, TEXT("DDS2_CLICK_PROBE install=0 reason=no_panel"));
            return;
        }
        TestButton = NewObject<UButton>(Anchor);
        UWidget* ButtonWidget = TestButton.Get();
        TestButton->OnClicked.AddDynamic(ButtonWidget, &UWidget::RemoveFromParent);
        const bool bInstalled = Panel->AddChild(ButtonWidget) != nullptr;
        UE_LOG(LogTemp, Display, TEXT("DDS2_CLICK_PROBE install=%d panel=%s"), bInstalled, *Panel->GetName());
        return;
    }
    const TSharedPtr<const FSlateUser> SlateUser = Anchor->GetOwningLocalPlayer()->GetSlateUser();
    UButton* Button = TestButton.Get();
    if (!SlateUser || !Button || !Button->GetParent())
    {
        UE_LOG(LogTemp, Warning, TEXT("DDS2_CLICK_PROBE prepared=0 slate_user=%d attached=%d"),
            SlateUser.IsValid(), Button && Button->GetParent());
        return;
    }

    const uint32 UserIndex = SlateUser->GetUserIndex();
    const FKey Confirm = EKeys::Gamepad_FaceButton_Bottom;
    const FKeyEvent Correct(Confirm, FModifierKeysState(), UserIndex, false, 0, 0);
    const FKeyEvent Repeat(Confirm, FModifierKeysState(), UserIndex, true, 0, 0);
    const FKeyEvent Wrong(EKeys::Gamepad_FaceButton_Left, FModifierKeysState(), UserIndex, false, 0, 0);
    Button->SetIsEnabled(false);
    const bool bDisabled = !UUserInterfaceLibrary::PressButtonIfAvailable(Button) && Button->GetParent();
    Button->SetIsEnabled(true);
    const bool bRepeat = !UUserInterfaceLibrary::PressButtonOnGamepadKey(Repeat, Confirm, Button) && Button->GetParent();
    const bool bWrong = !UUserInterfaceLibrary::PressButtonOnGamepadKey(Wrong, Confirm, Button) && Button->GetParent();
    const bool bClicked = UUserInterfaceLibrary::PressButtonOnGamepadKey(Correct, Confirm, Button) && !Button->GetParent();
    Button->RemoveFromParent();
    TestButton.Reset();
    UE_LOG(LogTemp, Display, TEXT("DDS2_CLICK_PROBE prepared=1 disabled_refused=%d repeat_refused=%d wrong_refused=%d clicked=%d"),
        bDisabled, bRepeat, bWrong, bClicked);
}

FAutoConsoleCommandWithWorldAndArgs ClickInputCommand(TEXT("DDS2.PIE.ClickProbe"),
    TEXT("Verify Slate activation and refusal through a disposable button in the live widget."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeClick));

int32 CountFirstRow(const UCustomTileView& View)
{
    TArray<FVector2D> Positions;
    for (const UUserWidget* Entry : View.GetDisplayedEntryWidgets())
    {
        if (Entry && Entry->IsRendered() && Entry->GetCachedGeometry().GetLocalSize().X > 0.0)
        {
            Positions.Add(Entry->GetCachedGeometry().LocalToAbsolute(FVector2D::ZeroVector));
        }
    }
    if (Positions.IsEmpty())
    {
        return 0;
    }
    double FirstY = Positions[0].Y;
    for (const FVector2D& Position : Positions)
    {
        FirstY = FMath::Min(FirstY, Position.Y);
    }
    return Positions.FilterByPredicate([FirstY](const FVector2D& Position)
    {
        return FMath::IsNearlyEqual(Position.Y, FirstY, 1.0);
    }).Num();
}

void ProbeLiveLayout(const TArray<FString>& Args, UWorld* World)
{
    static TWeakObjectPtr<UCustomTileView> Tile;
    static TWeakObjectPtr<UButton> Previous;
    static TWeakObjectPtr<UButton> Prompt;
    static int32 InitialColumns = 0;
    static int32 InitialConfiguredColumns = 0;
    if (Args.Num() != 2 || !World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
        !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEIndependentStubProbe")))
    {
        return;
    }
    auto* Anchor = FindObject<UUserWidget>(nullptr, *Args[0]);
    auto* AnchorPlayer = Anchor ? Anchor->GetOwningLocalPlayer() : nullptr;
    if (!AnchorPlayer || Anchor->GetWorld() != World)
    {
        return;
    }
    if (Args[1] == TEXT("prepare"))
    {
        Tile = Cast<UCustomTileView>(UUserInterfaceLibrary::FindFirstFocusableDescendant(Anchor));
        auto* Panel = Cast<UPanelWidget>(Anchor->GetRootWidget());
        if (!Tile.IsValid() || !Anchor->WidgetTree || !Panel || !Panel->CanHaveMultipleChildren())
        {
            UE_LOG(LogTemp, Warning, TEXT("DDS2_LAYOUT_PROBE prepared=0 tile=%d panel=%s"),
                Tile.IsValid(), *GetNameSafe(Panel));
            return;
        }
        InitialColumns = CountFirstRow(*Tile.Get());
        const auto* ColumnProperty = FindFProperty<FIntProperty>(Tile->GetClass(), TEXT("EntriesPerRow"));
        InitialConfiguredColumns = ColumnProperty ? ColumnProperty->GetPropertyValue_InContainer(Tile.Get()) : 0;
        Tile->SetEntriesPerRow(2);
        Previous = Anchor->WidgetTree->ConstructWidget<UButton>();
        Prompt = Anchor->WidgetTree->ConstructWidget<UButton>();
        Prompt->SetVisibility(ESlateVisibility::Collapsed);
        Panel->AddChild(Previous.Get());
        Panel->AddChild(Prompt.Get());
        return;
    }
    if (!Tile.IsValid())
    {
        return;
    }
    if (Args[1] == TEXT("verify"))
    {
        const int32 TwoColumns = CountFirstRow(*Tile.Get());
        auto* Hint = Tile->GetTypedOuter<UUserWidget>();
        auto* OwnerController = Anchor->GetOwningPlayer();
        const auto SlateUser = AnchorPlayer->GetSlateUser();
        if (Hint && Hint != Anchor && OwnerController && SlateUser && Previous.IsValid() && Prompt.IsValid())
        {
            Previous->SetUserFocus(OwnerController);
            const bool bPrevious = Previous->HasUserFocus(OwnerController);
            UHintBrowsingLibrary::ShowWhileHintsToBrowse(Prompt.Get(), Anchor, Hint->GetClass());
            const bool bShown = Prompt->IsVisible() && UHintBrowsingLibrary::HasHintsToBrowse(Anchor, Hint->GetClass());
            const uint32 UserIndex = SlateUser->GetUserIndex();
            const FKeyEvent RightStick(EKeys::Gamepad_RightThumbstick, FModifierKeysState(), UserIndex, false, 0, 0);
            const FKeyEvent Other(EKeys::Gamepad_LeftThumbstick, FModifierKeysState(), UserIndex, false, 0, 0);
            const bool bWrongRefused = !UHintBrowsingLibrary::HandleHintBrowsingKey(Anchor, Other, Hint->GetClass());
            const bool bEntered = UHintBrowsingLibrary::HandleHintBrowsingKey(Anchor, RightStick, Hint->GetClass()) &&
                UHintBrowsingLibrary::IsBrowsingHints() && UUserInterfaceLibrary::HasFocusWithin(Hint);
            UHintBrowsingLibrary::StopBrowsingHints(true);
            const bool bRestored = !UHintBrowsingLibrary::IsBrowsingHints() && Previous->HasUserFocus(OwnerController);
            const ESlateVisibility OldVisibility = Hint->GetVisibility();
            Hint->SetVisibility(ESlateVisibility::Collapsed);
            UHintBrowsingLibrary::ShowWhileHintsToBrowse(Prompt.Get(), Anchor, Hint->GetClass());
            const bool bHidden = !Prompt->IsVisible() && !UHintBrowsingLibrary::HasHintsToBrowse(Anchor, Hint->GetClass()) &&
                !UHintBrowsingLibrary::HandleHintBrowsingKey(Anchor, RightStick, Hint->GetClass());
            Hint->SetVisibility(OldVisibility);
            UE_LOG(LogTemp, Display,
                TEXT("DDS2_HINT_PROBE prepared=1 prior=%d shown=%d wrong_refused=%d entered=%d restored=%d hidden_refused=%d"),
                bPrevious, bShown, bWrongRefused, bEntered, bRestored, bHidden);
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("DDS2_HINT_PROBE prepared=0 hint=%s prior=%d prompt=%d slate_user=%d"),
                *GetNameSafe(Hint), Previous.IsValid(), Prompt.IsValid(), SlateUser.IsValid());
        }
        if (Previous.IsValid())
        {
            Previous->RemoveFromParent();
        }
        if (Prompt.IsValid())
        {
            Prompt->RemoveFromParent();
        }
        Tile->SetEntriesPerRow(InitialConfiguredColumns);
        UE_LOG(LogTemp, Display, TEXT("DDS2_LAYOUT_PROBE baseline=%d adjusted=%d"), InitialColumns, TwoColumns);
    }
    else if (Args[1] == TEXT("finish"))
    {
        UE_LOG(LogTemp, Display, TEXT("DDS2_LAYOUT_PROBE restored=%d"), CountFirstRow(*Tile.Get()));
        Tile.Reset();
        Previous.Reset();
        Prompt.Reset();
    }
}

FAutoConsoleCommandWithWorldAndArgs LayoutInputCommand(TEXT("DDS2.PIE.LiveLayoutProbe"),
    TEXT("Check rendered tile columns and R3 hint focus on the live inventory widget."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeLiveLayout));

void ProbeWidgetOverlays(const TArray<FString>& Args, UWorld* World)
{
    static TWeakObjectPtr<UDdsNavigationButton> Button;
    static TWeakObjectPtr<UTextBlock> Tooltip;
    static TWeakObjectPtr<UUserWidget> Preview;
    static TWeakObjectPtr<UMenuAnchor> Menu;
    static FVector2D FirstPosition;
    static bool bAllowTooltips = false;
    if (Args.Num() != 2 || !World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
        !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEIndependentStubProbe")))
    {
        return;
    }
    auto* Anchor = FindObject<UUserWidget>(nullptr, *Args[0]);
    auto* Player = Anchor ? Anchor->GetOwningLocalPlayer() : nullptr;
    auto* Controller = Anchor ? Anchor->GetOwningPlayer() : nullptr;
    auto* Viewport = UGameViewportSubsystem::Get(World);
    if (!Player || !Controller || !Viewport || Anchor->GetWorld() != World) return;
    auto* Held = Player->GetSubsystem<UHeldItemPreviewSubsystem>();
    if (!Held) return;

    if (Args[1] == TEXT("prepare"))
    {
        auto* Panel = Cast<UPanelWidget>(Anchor->GetRootWidget());
        if (!Panel || !Panel->CanHaveMultipleChildren() || !Anchor->WidgetTree) return;
        Button = Anchor->WidgetTree->ConstructWidget<UDdsNavigationButton>();
        Tooltip = Anchor->WidgetTree->ConstructWidget<UTextBlock>();
        Tooltip->SetText(FText::FromString(TEXT("PIE focus tooltip")));
        Preview = CreateWidget<UUserWidget>(Controller, Anchor->GetClass());
        Menu = Anchor->WidgetTree->ConstructWidget<UMenuAnchor>();
        auto* MenuType = FindFProperty<FClassProperty>(Menu->GetClass(), TEXT("MenuClass"));
        if (!MenuType || !Preview.IsValid()) return;
        MenuType->SetObjectPropertyValue_InContainer(Menu.Get(), Anchor->GetClass());
        Panel->AddChild(Button.Get());
        Panel->AddChild(Menu.Get());
        auto& Slate = FSlateApplication::Get();
        // The private desktop cannot move the platform cursor. Use Slate's
        // cursor, then restore the original after the preview check.
        Slate.UsePlatformCursorForCursorUser(false);
        const FGeometry Screen = UWidgetLayoutLibrary::GetPlayerScreenWidgetGeometry(Controller);
        Slate.SetCursorPos(Screen.LocalToAbsolute(Screen.GetLocalSize() * 0.25));
        Held->SetHeldItemPreview(Anchor, Preview.Get());
        Held->ClearHeldItemPreview(Preview.Get());
        const bool bHeld = Viewport->IsWidgetAdded(Preview.Get()) &&
            Preview->GetVisibility() == ESlateVisibility::HitTestInvisible;
        UE_LOG(LogTemp, Display, TEXT("DDS2_OVERLAY_PROBE foreign_clear_refused=%d"), bHeld);
        return;
    }
    if (!Button.IsValid() || !Tooltip.IsValid() || !Preview.IsValid() || !Menu.IsValid()) return;
    if (Args[1] == TEXT("focus"))
    {
        const auto EntrySlot = Viewport->GetWidgetSlot(Preview.Get());
        FirstPosition = FVector2D(EntrySlot.Offsets.Left, EntrySlot.Offsets.Top);
        const FGeometry Screen = UWidgetLayoutLibrary::GetPlayerScreenWidgetGeometry(Controller);
        FSlateApplication::Get().SetCursorPos(Screen.LocalToAbsolute(Screen.GetLocalSize() * 0.5));
        Button->SetNavigationFocusable(false);
        const auto Slate = Button->GetCachedWidget();
        const bool bDisabled = Slate && !Slate->SupportsKeyboardFocus();
        Button->SetNavigationFocusable(true);
        const bool bEnabled = Slate && Slate->SupportsKeyboardFocus();
        Button->SetUserFocus(Controller);
        UE_LOG(LogTemp, Display, TEXT("DDS2_OVERLAY_PROBE navigation_disabled=%d navigation_enabled=%d focused=%d"),
            bDisabled, bEnabled, Button->HasUserFocus(Controller));
        UUserInterfaceLibrary::ShowFloatingTooltipWhileFocused(Button.Get(), Tooltip.Get(), {}, {}, 6.f, 100,
            nullptr, nullptr, nullptr);
        return;
    }
    if (Args[1] == TEXT("clear"))
    {
        const auto EntrySlot = Viewport->GetWidgetSlot(Preview.Get());
        const FVector2D NewPosition(EntrySlot.Offsets.Left, EntrySlot.Offsets.Top);
        const FGeometry Screen = UWidgetLayoutLibrary::GetPlayerScreenWidgetGeometry(Controller);
        const FVector2D Cursor = Screen.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos());
        const bool bFollowsCursor = !NewPosition.Equals(FirstPosition, 1.0) && NewPosition.Equals(Cursor, 1.0);
        FSlateApplication::Get().UsePlatformCursorForCursorUser(true);
        const bool bFocusedTooltip = Viewport->IsWidgetAdded(Tooltip.Get()) &&
            Tooltip->GetVisibility() == ESlateVisibility::HitTestInvisible;
        UUserInterfaceLibrary::HideFloatingTooltip(Button.Get());
        Held->ClearHeldItemPreview(Anchor);
        bAllowTooltips = FSlateApplication::Get().GetAllowTooltips();
        Menu->Open(false);
        UUserInterfaceLibrary::SuppressHoverTooltipsWhileMenuOpen(Menu.Get());
        UE_LOG(LogTemp, Display, TEXT("DDS2_OVERLAY_PROBE tooltip_shown=%d tooltip_hidden=%d owner_clear=%d menu_open=%d hover_suppressed=%d cursor_follow=%d"),
            bFocusedTooltip, !Viewport->IsWidgetAdded(Tooltip.Get()), !Viewport->IsWidgetAdded(Preview.Get()),
            Menu->IsOpen(), !FSlateApplication::Get().GetAllowTooltips(), bFollowsCursor);
        Menu->Close();
        return;
    }
    if (Args[1] == TEXT("finish"))
    {
        UE_LOG(LogTemp, Display, TEXT("DDS2_OVERLAY_PROBE hover_restored=%d"),
            FSlateApplication::Get().GetAllowTooltips() == bAllowTooltips);
        Button->RemoveFromParent();
        Menu->RemoveFromParent();
        Button.Reset();
        Tooltip.Reset();
        Preview.Reset();
        Menu.Reset();
    }
}

FAutoConsoleCommandWithWorldAndArgs WidgetOverlayCommand(TEXT("DDS2.PIE.WidgetOverlayProbe"),
    TEXT("Check focus, held previews and tooltips in the isolated inventory UI."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ProbeWidgetOverlays));
}

#endif
