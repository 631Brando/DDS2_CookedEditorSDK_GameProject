#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/DragDropOperation.h"
#include "Blueprint/UserWidget.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InventoryComponent.h"
#include "InventorySpecialSlotData.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Slate/UMGDragDropOp.h"
#include "UObject/UnrealType.h"
#include "Widgets/SWindow.h"

namespace
{
void PointerStep(const TArray<FString>& Args, UWorld* World)
{
    if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
        !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEInventoryRouteProbe")) ||
        !FSlateApplication::IsInitialized() || Args.Num() != 6)
    {
        return;
    }
    const UUserWidget* Anchor = FindObject<UUserWidget>(nullptr, *Args[0]);
    const auto SlateWidget = Anchor ? Anchor->GetCachedWidget() : nullptr;
    if (!SlateWidget || Anchor->GetWorld() != World)
    {
        return;
    }
    FSlateApplication& App = FSlateApplication::Get();
    const auto Window = App.FindWidgetWindow(SlateWidget.ToSharedRef());
    if (!Window || !Window->GetNativeWindow())
    {
        return;
    }

    const FVector2D Origin = Window->GetPositionInScreen();
    const FVector2D Size = Window->GetSizeInScreen();
    const FVector2D From = Origin + Size * FVector2D(FCString::Atod(*Args[2]), FCString::Atod(*Args[3]));
    const FVector2D To = Origin + Size * FVector2D(FCString::Atod(*Args[4]), FCString::Atod(*Args[5]));
    const int32 Phase = FCString::Atoi(*Args[1]);
    const FKey Left = EKeys::LeftMouseButton;
    TSet<FKey> Held;
    if (Phase < 3)
    {
        Held.Add(Left);
    }
    const FVector2D StartMove = From + FVector2D(18, 12);
    const FVector2D Position = Phase == 0 ? From : Phase == 1 ? StartMove : To;
    const FVector2D Previous = Phase < 2 ? From : Phase == 2 ? StartMove : To;
    const FPointerEvent Event(0, Position, Previous, Held, Phase == 0 || Phase == 3 ? Left : EKeys::Invalid,
        0.0f, FModifierKeysState());
    bool Handled;
    if (Phase == 0)
    {
        Handled = App.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), Event);
    }
    else if (Phase == 3)
    {
        Handled = App.ProcessMouseButtonUpEvent(Event);
    }
    else
    {
        Handled = App.ProcessMouseMoveEvent(Event);
    }
    UE_LOG(LogTemp, Display, TEXT("DDS2_SLOT_POINTER phase=%d handled=%d dragging=%d pos=%s size=%s"),
        Phase, Handled, App.IsDragDropping(), *Position.ToString(), *Size.ToString());
    const TSharedPtr<FDragDropOperation> Drag = App.GetDragDroppingContent();
    if (Phase == 2 && Drag && Drag->IsOfType<FUMGDragDropOp>())
    {
        const UDragDropOperation* Payload = StaticCastSharedPtr<FUMGDragDropOp>(Drag)->GetOperation();
        if (!Payload)
        {
            return;
        }
        FString Properties;
        for (TFieldIterator<FNameProperty> It(Payload->GetClass()); It; ++It)
        {
            Properties += FString::Printf(TEXT(" %s=%s"), *It->GetName(),
                *It->GetPropertyValue_InContainer(Payload).ToString());
        }
        UE_LOG(LogTemp, Display, TEXT("DDS2_SLOT_POINTER payload=%s%s"), *Payload->GetClass()->GetName(), *Properties);
    }
}

FAutoConsoleCommandWithWorldAndArgs SlotPointerCommand(TEXT("DDS2.PIE.SlotPointer"),
    TEXT("Drive a Slate pointer in the isolated PIE inventory probe."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&PointerStep));

void RunInventoryStateProbe(UWorld* World)
{
    if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
        !FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEInventoryRouteProbe")))
    {
        return;
    }
    APlayerController* Controller = World->GetFirstPlayerController();
    APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
    UInventoryComponent* Live = Pawn ? Pawn->FindComponentByClass<UInventoryComponent>() : nullptr;
    if (!Live)
    {
        UE_LOG(LogTemp, Warning, TEXT("DDS2_INVENTORY_STATE_PROBE prepared=0"));
        return;
    }
    const auto NewFixture = [Pawn, Live]()
    {
        auto* Storage = NewObject<UInventoryComponent>(Pawn);
        Storage->InventoryConfig = Live->InventoryConfig;
        Storage->ItemDatabase = Live->ItemDatabase;
        Storage->ConfigDatabase = Live->ConfigDatabase;
        Storage->SetBlockInventoryUpdate(true);
        return Storage;
    };
    UInventoryComponent* First = NewFixture();
    UInventoryComponent* Second = NewFixture();
    FInventoryObjectData Amber = First->ConstructInventoryDefaults(TEXT("ITEM-STONE-AMBER"));
    FInventoryObjectData Bag = Second->ConstructInventoryDefaults(TEXT("CLOTH-FANNYPACK"));
    Amber.CurStack = 2;
    Bag.CurHealth = 31.0f;
    int32 FirstRemaining = 2;
    int32 SecondRemaining = 1;
    First->AddSpecificItem(Amber, false, FirstRemaining, 2, 0);
    Second->AddSpecificItem(Bag, false, SecondRemaining, 1, 0);
    if (FirstRemaining || SecondRemaining || !First->AssignedIndexes.Contains(0) || !Second->AssignedIndexes.Contains(0))
    {
        UE_LOG(LogTemp, Warning, TEXT("DDS2_INVENTORY_STATE_PROBE prepared=0 left=(%d,%d)"),
            FirstRemaining, SecondRemaining);
        return;
    }
    const FGuid AmberID = First->AssignedIndexes.FindChecked(0);
    const FGuid BagID = Second->AssignedIndexes.FindChecked(0);
    FInventoryObjectData Stale = First->StoredItems.FindChecked(AmberID);
    ++Stale.CurStack;
    const auto ActualBag = Second->StoredItems.FindChecked(BagID);
    const bool bStaleRefused = !Second->CanSwapStacks(First, Stale, ActualBag);
    const bool bSwapped = First->SwapStacksWith(Second, AmberID, BagID);
    const auto* Left = First->StoredItems.Find(BagID);
    const auto* Right = Second->StoredItems.Find(AmberID);
    const bool bPreserved = First->StoredItems.Num() == 1 && Second->StoredItems.Num() == 1 &&
        Left && Left->StackGuid == BagID && Left->ItemId == Bag.ItemId && Left->CurHealth == 31.0f &&
        Left->CurStack == 1 && Left->IndexPlacement == 0 && First->AssignedIndexes.FindRef(0) == BagID &&
        Right && Right->StackGuid == AmberID && Right->ItemId == Amber.ItemId && Right->CurStack == 2 &&
        Right->IndexPlacement == 0 && Second->AssignedIndexes.FindRef(0) == AmberID;
    FInventoryObjectData Update = First->StoredItems.FindRef(BagID);
    Update.CurHealth = 19.0f;
    Update.IndexPlacement = 3;
    const bool bReplaced = First->ReplaceStack(BagID, Update) &&
        First->AssignedIndexes.FindRef(0) == BagID && First->StoredItems.FindRef(BagID).IndexPlacement == 0 &&
        First->StoredItems.FindRef(BagID).CurHealth == 19.0f;
    ++Update.CurStack;
    const bool bInvalidReplacement = !First->ReplaceStack(BagID, Update) &&
        First->StoredItems.FindRef(BagID).CurStack == 1 && First->StoredItems.FindRef(BagID).CurHealth == 19.0f;
    UE_LOG(LogTemp, Display, TEXT("DDS2_INVENTORY_STATE_PROBE prepared=1 stale_refused=%d swapped=%d preserved=%d replaced=%d invalid_replacement_refused=%d"),
        bStaleRefused, bSwapped, bPreserved, bReplaced, bInvalidReplacement);

    auto* Types = NewObject<UDataTable>(First);
    Types->RowStruct = FInventorySpecialSlotData::StaticStruct();
    const FName ProbeSlot(TEXT("SDK-SPECIAL-PROBE"));
    FInventorySpecialSlotData SlotDefinition;
    SlotDefinition.SpecialTypeFilter = TEXT("BACKPACK");
    Types->AddRow(ProbeSlot, SlotDefinition);
    First->SpecialSlotsDT = Types;
    FInventoryObjectData Original = First->ConstructInventoryDefaults(TEXT("CLOTH-BACKPACK-STRING"));
    Original.CurHealth = 42.0f;
    FInventoryObjectData Detached = First->ConstructInventoryDefaults(TEXT("CLOTH-FANNYPACK"));
    Detached.CurHealth = 31.0f;
    FInventoryObjectData Returned;
    const bool bSeeded = First->TrySetSpecialSlotContent(ProbeSlot, Original);
    const bool bDuplicateRefused = !First->ReplaceSlotItem(ProbeSlot, First->StoredItems.FindRef(BagID), Returned) &&
        !Returned.StackGuid.IsValid();
    FInventoryObjectData WrongType = First->ConstructInventoryDefaults(TEXT("ITEM-STONE-AMBER"));
    const bool bWrongTypeRefused = !First->ReplaceSlotItem(ProbeSlot, WrongType, Returned) &&
        !Returned.StackGuid.IsValid() && First->GetSpecialSlotContent(ProbeSlot).ObjectData.StackGuid == Original.StackGuid;
    const bool bReplacedSlot = First->ReplaceSlotItem(ProbeSlot, Detached, Returned) &&
        Returned.StackGuid == Original.StackGuid && Returned.CurHealth == 42.0f &&
        First->GetSpecialSlotContent(ProbeSlot).ObjectData.StackGuid == Detached.StackGuid &&
        First->GetSpecialSlotContent(ProbeSlot).ObjectData.CurStack == 1;
    UE_LOG(LogTemp, Display,
        TEXT("DDS2_SPECIAL_SLOT_PROBE seeded=%d duplicate_refused=%d type_refused=%d replaced=%d"),
        bSeeded, bDuplicateRefused, bWrongTypeRefused, bReplacedSlot);
}

FAutoConsoleCommandWithWorld InventoryStateProbeCommand(TEXT("DDS2.PIE.InventoryStateProbe"),
    TEXT("Check cross-container swaps and stale payload rejection in an isolated PIE fixture."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&RunInventoryStateProbe));
}

#endif
