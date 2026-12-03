#include "KeyBindingLibrary.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EnhancedInputLibrary.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"
#include "PieActionBar.h"

namespace
{
bool CanEditMappingContext(const UInputMappingContext* Context)
{
    if (!PieActionBar::IsRequested() || !IsValid(Context) || Context->IsTemplate() || Context->IsAsset()) {
        return false;
    }

    const UObject* Outer = Context->GetOuter();
    if (const UWorld* World = Outer ? Outer->GetWorld() : nullptr) {
        return World->WorldType == EWorldType::PIE && World->GetNetMode() == NM_Standalone;
    }

    // An unattached, transient copy is editable only once a local PIE player uses it.
    if (Context->GetPackage() != GetTransientPackage() || !GEngine) return false;
    for (const FWorldContext& WorldContext : GEngine->GetWorldContexts()) {
        const UGameInstance* Instance = WorldContext.OwningGameInstance;
        if (!Instance) continue;
        for (const ULocalPlayer* Player : Instance->GetLocalPlayers()) {
            if (!PieActionBar::IsEnabled(Player)) continue;
            const UEnhancedInputLocalPlayerSubsystem* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
            if (Input && Input->HasMappingContext(Context)) return true;
        }
    }
    return false;
}

bool IsBindingKey(const FKey& Key)
{
    return Key.IsValid() && !Key.IsTouch();
}

int32 FindUniqueMapping(const TArray<FEnhancedActionKeyMapping>& Mappings,
    TFunctionRef<bool(const FEnhancedActionKeyMapping&)> Matches)
{
    int32 Result = INDEX_NONE;
    for (int32 Index = 0; Index < Mappings.Num(); ++Index) {
        if (!Matches(Mappings[Index])) continue;
        if (Result != INDEX_NONE) return INDEX_NONE;
        Result = Index;
    }
    return Result;
}
}

UKeyBindingLibrary::UKeyBindingLibrary() {
}

bool UKeyBindingLibrary::ResetKeyBindings(APlayerController* PlayerController, UInputMappingContext* Context, UInputMappingContext* Defaults) {
    if (!PlayerController || !PieActionBar::IsEnabled(PlayerController->GetLocalPlayer()) ||
        !CanEditMappingContext(Context) || !IsValid(Defaults)) return false;

    const UWorld* ContextWorld = Context->GetOuter()->GetWorld();
    if (ContextWorld) {
        if (ContextWorld != PlayerController->GetWorld()) return false;
    } else {
        const UEnhancedInputLocalPlayerSubsystem* Input =
            PlayerController->GetLocalPlayer()->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
        if (!Input || !Input->HasMappingContext(Context)) return false;
    }

    if (Context == Defaults) return true;
    const TArray<FEnhancedActionKeyMapping>& DefaultMappings = Defaults->GetMappings();
    if (DefaultMappings.ContainsByPredicate([](const FEnhancedActionKeyMapping& Mapping) { return !IsValid(Mapping.Action.Get()); })) {
        return false;
    }

    Context->UnmapAll();
    for (const FEnhancedActionKeyMapping& Mapping : DefaultMappings) {
        Context->MapKey(Mapping.Action.Get(), Mapping.Key) = Mapping;
    }
    return true;
}

bool UKeyBindingLibrary::RemapActionKey(UInputMappingContext* Context, const UInputAction* Action, FKey OldKey, FKey NewKey) {
    if (!CanEditMappingContext(Context) || !IsValid(Action) || !IsBindingKey(OldKey) || !IsBindingKey(NewKey) ||
        OldKey.IsGamepadKey() != NewKey.IsGamepadKey()) return false;

    const TArray<FEnhancedActionKeyMapping>& Mappings = Context->GetMappings();
    const int32 Index = FindUniqueMapping(Mappings, [&](const FEnhancedActionKeyMapping& Mapping) {
        return Mapping.Action.Get() == Action && Mapping.Key == OldKey;
    });
    if (Index == INDEX_NONE) return false;
    if (OldKey == NewKey) return true;
    if (Mappings.ContainsByPredicate([&](const FEnhancedActionKeyMapping& Mapping) {
        return Mapping.Action.Get() == Action && Mapping.Key == NewKey;
    })) return false;

    Context->GetMapping(Index).Key = NewKey;
    UEnhancedInputLibrary::RequestRebuildControlMappingsUsingContext(Context);
    return true;
}

bool UKeyBindingLibrary::DoActionsShareKey(const APlayerController* PlayerController, const UInputAction* ActionA, const UInputAction* ActionB, bool bGamepadKeys) {
    const ULocalPlayer* Player = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
    if (!PieActionBar::IsEnabled(Player) || !IsValid(ActionA) || !IsValid(ActionB)) return false;

    const UEnhancedInputLocalPlayerSubsystem* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
    if (!Input) return false;
    const TArray<FKey> KeysB = Input->QueryKeysMappedToAction(ActionB);
    for (const FKey& Key : Input->QueryKeysMappedToAction(ActionA)) {
        if (IsBindingKey(Key) && Key.IsGamepadKey() == bGamepadKeys && KeysB.Contains(Key)) return true;
    }
    return false;
}

int32 UKeyBindingLibrary::ApplySavedKeyBindings(UInputMappingContext* Context, const TArray<FEnhancedActionKeyMapping>& SavedMappings, bool bApplyGamepadKeys) {
    if (!CanEditMappingContext(Context)) return 0;

    int32 Changed = 0;
    for (const FEnhancedActionKeyMapping& Saved : SavedMappings) {
        if (!IsValid(Saved.Action.Get()) || !IsBindingKey(Saved.Key) ||
            (Saved.Key.IsGamepadKey() && !bApplyGamepadKeys)) continue;

        const FName MappingName = Saved.GetMappingName();
        const auto MatchesSlot = [&](const FEnhancedActionKeyMapping& Mapping) {
            return Mapping.Action == Saved.Action && IsBindingKey(Mapping.Key) &&
                Mapping.Key.IsGamepadKey() == Saved.Key.IsGamepadKey() && Mapping.GetMappingName() == MappingName;
        };

        // Neither the key nor array position identifies a changed binding with multiple candidates.
        const int32 Index = FindUniqueMapping(Context->GetMappings(), MatchesSlot);
        if (Index == INDEX_NONE || FindUniqueMapping(SavedMappings, MatchesSlot) == INDEX_NONE) continue;

        FEnhancedActionKeyMapping& Mapping = Context->GetMapping(Index);
        if (Mapping.Key != Saved.Key) {
            Mapping.Key = Saved.Key;
            ++Changed;
        }
    }
    if (Changed > 0) UEnhancedInputLibrary::RequestRebuildControlMappingsUsingContext(Context);
    return Changed;
}


