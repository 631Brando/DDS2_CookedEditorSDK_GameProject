#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "ActionBarActionData.h"
#include "ActionBarContext.h"
#include "ActionBarInputDeviceManager.h"
#include "ActionBarSubsystem.h"
#include "Components/Widget.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputLibrary.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "KeyBindingLibrary.h"
#include "PadGlyphRichTextDecorator.h"
#include "PieActionBar.h"
#include "UObject/UObjectIterator.h"

namespace
{
void RunBindingProbe(APlayerController& PC, UEnhancedInputLocalPlayerSubsystem& Input)
{
    UInputAction* ActionA = NewObject<UInputAction>(&PC);
    UInputAction* ActionB = NewObject<UInputAction>(&PC);
    UInputMappingContext* Defaults = NewObject<UInputMappingContext>(&PC);
    UInputMappingContext* Working = NewObject<UInputMappingContext>(&PC);
    Defaults->MapKey(ActionA, EKeys::I);
    Defaults->MapKey(ActionA, EKeys::Gamepad_FaceButton_Bottom);
    Defaults->MapKey(ActionB, EKeys::O);
    FModifyContextOptions Options;
    Options.bForceImmediately = true;
    Input.AddMappingContext(Working, 1000, Options);
    const bool bInitialized = UKeyBindingLibrary::ResetKeyBindings(&PC, Working, Defaults);
    const bool bMapped = UKeyBindingLibrary::RemapActionKey(Working, ActionA, EKeys::I, EKeys::U) &&
        UKeyBindingLibrary::RemapActionKey(Working, ActionB, EKeys::O, EKeys::U);
    const bool bWrongFamilyRefused =
        !UKeyBindingLibrary::RemapActionKey(Working, ActionA, EKeys::U, EKeys::Gamepad_FaceButton_Right);
    UEnhancedInputLibrary::RequestRebuildControlMappingsUsingContext(Working, true);
    const bool bShared = UKeyBindingLibrary::DoActionsShareKey(&PC, ActionA, ActionB, false) &&
        !UKeyBindingLibrary::DoActionsShareKey(&PC, ActionA, ActionB, true);

    TArray<FEnhancedActionKeyMapping> Saved;
    Saved.Emplace(ActionA, EKeys::Y);
    Saved.Emplace(ActionA, EKeys::Gamepad_FaceButton_Right);
    const int32 KeyboardCount = UKeyBindingLibrary::ApplySavedKeyBindings(Working, Saved, false);
    const bool bKeyboardOnly = KeyboardCount == 1 && Working->GetMappings().ContainsByPredicate(
        [ActionA](const FEnhancedActionKeyMapping& Mapping) {
            return Mapping.Action == ActionA && Mapping.Key == EKeys::Gamepad_FaceButton_Bottom;
        });
    const int32 GamepadCount = UKeyBindingLibrary::ApplySavedKeyBindings(Working, Saved, true);
    const bool bReset = UKeyBindingLibrary::ResetKeyBindings(&PC, Working, Defaults) &&
        Working->GetMappings().Num() == 3 &&
        Working->GetMappings()[0].Key == EKeys::I && Working->GetMappings()[1].Key == EKeys::Gamepad_FaceButton_Bottom &&
        Working->GetMappings()[2].Key == EKeys::O && Defaults->GetMappings()[0].Key == EKeys::I;
    Input.RemoveMappingContext(Working, Options);
    UE_LOG(LogTemp, Display,
        TEXT("DDS2_BINDING_PROBE initialized=%d remapped=%d wrong_family_refused=%d conflict=%d keyboard_only=%d gamepad_count=%d reset=%d"),
        bInitialized, bMapped, bWrongFamilyRefused, bShared, bKeyboardOnly, GamepadCount, bReset);
}

void RunActionProbe(UWorld* World)
{
    APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
    ULocalPlayer* Player = PC ? PC->GetLocalPlayer() : nullptr;
    if (!PieActionBar::IsEnabled(Player) || !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEInventoryRouteProbe")))
    {
        return;
    }

    UActionBarSubsystem* Bar = Player->GetSubsystem<UActionBarSubsystem>();
    UActionBarInputDeviceManager* Devices = Player->GetSubsystem<UActionBarInputDeviceManager>();
    auto* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
    UInputAction* InventoryAction = nullptr;
    if (Input)
    {
        for (TObjectIterator<UInputAction> It; It; ++It)
        {
            if (Input->QueryKeysMappedToAction(*It).Contains(EKeys::I))
            {
                InventoryAction = *It;
                break;
            }
        }
    }
    if (!Bar || !Devices || !InventoryAction)
    {
        UE_LOG(LogTemp, Warning, TEXT("DDS2_ACTION_PROBE prepared=0 bar=%d devices=%d mapping=%d"),
            Bar != nullptr, Devices != nullptr, InventoryAction != nullptr);
        return;
    }

    const int32 LiveEntries = Bar->GetCurrentEntries().Num();
    UActionBarContext* PreviousContext = Bar->GetCurrentContext();
    const auto PreviousDevice = Devices->GetCurrentInputDeviceType();
    UActionBarContext* Context = NewObject<UActionBarContext>();
    UActionBarActionData* Action = NewObject<UActionBarActionData>(Context);
    Action->DisplayName = FText::FromString(TEXT("Inventory probe"));
    Action->InputAction = InventoryAction;
    Action->bHideWhenNoInputToShow = true;
    Action->Priority = 17;
    auto& Override = Action->DeviceInputHintOverrides.AddDefaulted_GetRef();
    Override.DeviceType = EActionBarInputDeviceType::Xbox;
    auto& Token = Override.Tokens.AddDefaulted_GetRef();
    Token.Type = EActionBarInputHintTokenType::Key;
    Token.Key = EKeys::Gamepad_FaceButton_Bottom;
    Context->Actions.Add(Action);

    Devices->SetCurrentInputDeviceType(EActionBarInputDeviceType::KeyboardMouse);
    Bar->SetContext(Context, true);
    const auto Keyboard = Bar->GetCurrentEntries();
    const bool bKeyboard = Keyboard.Num() == 1 && Keyboard[0].Priority == 17 &&
        Keyboard[0].Glyphs.ContainsByPredicate([](const FActionBarGlyphData& Glyph) { return Glyph.Key == EKeys::I; });
    Devices->SetCurrentInputDeviceType(EActionBarInputDeviceType::Xbox);
    Bar->Refresh();
    const auto Gamepad = Bar->GetCurrentEntries();
    const bool bGamepad = Gamepad.Num() == 1 && Gamepad[0].Glyphs.Num() == 1 &&
        Gamepad[0].Glyphs[0].Key == EKeys::Gamepad_FaceButton_Bottom &&
        Gamepad[0].Glyphs[0].DeviceType == EActionBarInputDeviceType::Xbox;
    const bool bHidden = Bar->HideAction(Action, true) && Bar->GetCurrentEntries().IsEmpty();
    int32 Decorators = 0;
    bool bPlayStationSelection = true;
    for (TObjectIterator<UPadGlyphRichTextDecorator> It; It; ++It)
    {
        const UWidget* Owner = It->GetTypedOuter<UWidget>();
        if (!Owner || Owner->GetOwningLocalPlayer() != Player)
        {
            continue;
        }
        ++Decorators;
        Devices->SetCurrentInputDeviceType(EActionBarInputDeviceType::Xbox);
        const bool bXbox = !It->UsesPlayStationImages();
        Devices->SetCurrentInputDeviceType(EActionBarInputDeviceType::PlayStation);
        bPlayStationSelection &= bXbox && It->UsesPlayStationImages();
    }
    UE_LOG(LogTemp, Display,
        TEXT("DDS2_ACTION_PROBE prepared=1 keyboard=%d xbox_override=%d hide=%d initial_entries=%d action=%s decorators=%d ps_selection=%d"),
        bKeyboard, bGamepad, bHidden, LiveEntries, *GetNameSafe(Action->InputAction),
        Decorators, Decorators > 0 && bPlayStationSelection);
    Bar->SetContext(PreviousContext, true);
    Devices->SetCurrentInputDeviceType(PreviousDevice);
    RunBindingProbe(*PC, *Input);
}

FAutoConsoleCommandWithWorld ActionProbeCommand(TEXT("DDS2.PIE.ActionProbe"),
    TEXT("Check the release PIE input mapping and action bar in the isolated probe."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&RunActionProbe));
}

#endif
