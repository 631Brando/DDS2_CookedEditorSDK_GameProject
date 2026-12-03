#include "ActionBarSubsystem.h"
#include "ActionBarActionData.h"
#include "ActionBarContext.h"
#include "ActionBarGlyphResolver.h"
#include "ActionBarInputDeviceManager.h"
#include "ActionBarSettings.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Image.h"
#include "EnhancedInputSubsystems.h"
#include "InputGlyphDatabase.h"
#include "PieActionBar.h"
#include "Subsystems/SubsystemCollection.h"

namespace
{
bool IsOwningPlayerWidgetShown(ULocalPlayer& Player, TSubclassOf<UUserWidget> WidgetClass)
{
    if (!WidgetClass) return true;

    TArray<UUserWidget*> Widgets;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(&Player, Widgets, WidgetClass, false);
    return Widgets.ContainsByPredicate([&Player](const UUserWidget* Widget) {
        return Widget && Widget->GetOwningLocalPlayer() == &Player &&
            Widget->IsVisible() && Widget->GetCachedWidget().IsValid();
    });
}

TArray<FActionBarGlyphData> ResolveActionGlyphs(ULocalPlayer& Player, UActionBarActionData& Action,
    UInputGlyphDatabase* GlyphDatabase, EActionBarInputDeviceType DeviceType)
{
    const UInputGlyphDatabase* Database = GlyphDatabase ? GlyphDatabase : GetDefault<UInputGlyphDatabase>();
    if (Action.HasInputHintOverrideForDevice(DeviceType)) {
        return Database->ResolveInputHintTokens(Action.GetInputHintOverrideForDevice(DeviceType), DeviceType);
    }
    if (Action.HasInputHintOverride()) {
        return Database->ResolveInputHintTokens(Action.GetInputHintOverride(), DeviceType);
    }
    return UActionBarGlyphResolver::ResolveGlyphsForAction(&Player, Action.GetInputAction(), GlyphDatabase, DeviceType);
}
}

UActionBarSubsystem::UActionBarSubsystem() {
    this->CurrentContext = NULL;
    this->GlyphDatabase = NULL;
}

void UActionBarSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!PieActionBar::IsRequested()) return;

    if (UActionBarInputDeviceManager* Devices = Collection.InitializeDependency<UActionBarInputDeviceManager>()) {
        Devices->OnInputDeviceChanged.AddUniqueDynamic(this, &ThisClass::HandleInputDeviceChanged);
    }
    if (UEnhancedInputLocalPlayerSubsystem* Input = Collection.InitializeDependency<UEnhancedInputLocalPlayerSubsystem>()) {
        Input->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::HandleEnhancedInputMappingsRebuilt);
    }
}

void UActionBarSubsystem::Deinitialize()
{
    ULocalPlayer* Player = GetLocalPlayer();
    if (PieActionBar::IsRequested() && Player) {
        if (UActionBarInputDeviceManager* Devices = Player->GetSubsystem<UActionBarInputDeviceManager>()) {
            Devices->OnInputDeviceChanged.RemoveDynamic(this, &ThisClass::HandleInputDeviceChanged);
        }
        if (UEnhancedInputLocalPlayerSubsystem* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>()) {
            Input->ControlMappingsRebuiltDelegate.RemoveDynamic(this, &ThisClass::HandleEnhancedInputMappingsRebuilt);
        }
    }
    Super::Deinitialize();
}

void UActionBarSubsystem::ShowGamepadGlyph(UImage* Image, FKey Key) {
    ULocalPlayer* Player = Image ? Image->GetOwningLocalPlayer() : nullptr;
    if (!PieActionBar::IsEnabled(Player)) return;

    const UActionBarSubsystem* Bar = Player->GetSubsystem<UActionBarSubsystem>();
    UInputGlyphDatabase* Database = Bar ? Bar->GetGlyphDatabase() : nullptr;
    const UActionBarInputDeviceManager* Devices = Player->GetSubsystem<UActionBarInputDeviceManager>();
    if (!Database || !Devices) return;

    const FActionBarGlyphData Glyph = Database->ResolveGlyph(Key, Devices->GetGamepadGlyphDeviceType());
    Image->SetBrush(Glyph.Brush);
}

bool UActionBarSubsystem::ShowAction(UActionBarActionData* ActionData, bool bRefreshImmediately) {
    return SetActionShown(ActionData, true, bRefreshImmediately);
}

void UActionBarSubsystem::SetGlyphDatabase(UInputGlyphDatabase* NewGlyphDatabase, bool bRefreshImmediately) {
    if (!PieActionBar::IsEnabled(GetLocalPlayer())) return;

    GlyphDatabase = NewGlyphDatabase;
    if (bRefreshImmediately) Refresh();
}

void UActionBarSubsystem::SetContext(UActionBarContext* NewContext, bool bRefreshImmediately) {
    if (!PieActionBar::IsEnabled(GetLocalPlayer())) return;
    if (CurrentContext != NewContext) {
        CurrentContext = NewContext;
        ActiveActions.Reset();
        if (NewContext) {
            for (UActionBarActionData* Action : NewContext->GetActions()) {
                if (IsValid(Action)) ActiveActions.AddUnique(Action);
            }
        }
        OnActionBarContextChanged.Broadcast(NewContext);
    }
    if (bRefreshImmediately) Refresh();
}

bool UActionBarSubsystem::SetActionShown(UActionBarActionData* ActionData, bool bShown, bool bRefreshImmediately) {
    if (!PieActionBar::IsEnabled(GetLocalPlayer()) || !IsValid(ActionData)) return false;

    const bool bWasShown = ActiveActions.Contains(ActionData);
    if (bShown != bWasShown) {
        if (bShown) ActiveActions.Add(ActionData);
        else ActiveActions.RemoveSingle(ActionData);
        if (bRefreshImmediately) Refresh();
        return true;
    }
    return false;
}

void UActionBarSubsystem::Refresh() {
    ULocalPlayer* Player = GetLocalPlayer();
    if (!PieActionBar::IsEnabled(Player)) return;

    const UActionBarInputDeviceManager* Devices = Player->GetSubsystem<UActionBarInputDeviceManager>();
    const EActionBarInputDeviceType DeviceType = Devices ? Devices->GetCurrentInputDeviceType() :
        EActionBarInputDeviceType::KeyboardMouse;
    UInputGlyphDatabase* Database = GetGlyphDatabase();
    TArray<FActionBarEntryData> Entries;
    Entries.Reserve(ActiveActions.Num());
    for (UActionBarActionData* Action : ActiveActions) {
        if (!IsValid(Action) || !IsOwningPlayerWidgetShown(*Player, Action->ShowOnlyWhileWidgetShown)) continue;

        TArray<FActionBarGlyphData> Glyphs = ResolveActionGlyphs(*Player, *Action, Database, DeviceType);
        if (Action->bHideWhenNoInputToShow && Glyphs.IsEmpty()) continue;

        FActionBarEntryData& Entry = Entries.AddDefaulted_GetRef();
        Entry.ActionData = Action;
        Entry.DisplayName = Action->GetDisplayName();
        Entry.InputAction = Action->GetInputAction();
        Entry.Priority = Action->GetPriority();
        Entry.Glyphs = MoveTemp(Glyphs);
    }
    Entries.StableSort([](const FActionBarEntryData& A, const FActionBarEntryData& B) { return A.Priority > B.Priority; });
    CurrentEntries = MoveTemp(Entries);
    OnActionBarEntriesChanged.Broadcast(CurrentEntries);
}

bool UActionBarSubsystem::IsActionVisible(UActionBarActionData* ActionData) const {
    return PieActionBar::IsEnabled(GetLocalPlayer()) && IsValid(ActionData) &&
        CurrentEntries.ContainsByPredicate([ActionData](const FActionBarEntryData& Entry) { return Entry.ActionData == ActionData; });
}

bool UActionBarSubsystem::HideAction(UActionBarActionData* ActionData, bool bRefreshImmediately) {
    return SetActionShown(ActionData, false, bRefreshImmediately);
}

void UActionBarSubsystem::HandleInputDeviceChanged(EActionBarInputDeviceType PreviousDevice, EActionBarInputDeviceType NewDevice) {
    if (GetDefault<UActionBarSettings>()->bRefreshWhenInputDeviceChanges) Refresh();
}

void UActionBarSubsystem::HandleEnhancedInputMappingsRebuilt() {
    if (GetDefault<UActionBarSettings>()->bRefreshWhenEnhancedInputMappingsRebuild) Refresh();
}

UInputGlyphDatabase* UActionBarSubsystem::GetGlyphDatabase() const {
    if (!PieActionBar::IsEnabled(GetLocalPlayer())) return nullptr;
    return IsValid(GlyphDatabase) ? GlyphDatabase : GetDefault<UActionBarSettings>()->DefaultGlyphDatabase.LoadSynchronous();
}

TArray<FActionBarEntryData> UActionBarSubsystem::GetCurrentEntries() const {
    return PieActionBar::IsEnabled(GetLocalPlayer()) ? CurrentEntries : TArray<FActionBarEntryData>();
}

UActionBarContext* UActionBarSubsystem::GetCurrentContext() const {
    return PieActionBar::IsEnabled(GetLocalPlayer()) ? CurrentContext : nullptr;
}

TArray<UActionBarActionData*> UActionBarSubsystem::GetActiveActions() const {
    return PieActionBar::IsEnabled(GetLocalPlayer()) ? ActiveActions : TArray<UActionBarActionData*>();
}

void UActionBarSubsystem::Clear() {
    if (!PieActionBar::IsEnabled(GetLocalPlayer())) return;

    const bool bHadContext = CurrentContext != nullptr;
    CurrentContext = nullptr;
    ActiveActions.Reset();
    if (bHadContext) OnActionBarContextChanged.Broadcast(nullptr);
    Refresh();
}


