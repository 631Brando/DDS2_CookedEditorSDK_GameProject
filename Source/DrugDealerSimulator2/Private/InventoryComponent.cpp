#include "InventoryComponent.h"
#include "Math/UnrealMathUtility.h"
#include "Algo/AnyOf.h"
#include "CartelManagerComponent.h"
#include "Dom/JsonObject.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "AutoItemConvertion.h"
#include "ItemConvertionOutput.h"
#include "ContainerConfig.h"
#include "InventorySpecialSlotData.h"
#include "ItemPropertyData.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "PieOrdinaryCraft.h"
#include "UObject/Stack.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

// ---------------------------------------------------------------------------------------------
// REDACTED - implementations withheld.
//
// Every declaration below matches the real InventoryComponent.cpp exactly: same signatures, same
// order, same parameter names. Only the bodies are removed. This is the form that is safe to
// share: the real implementation came from the game's developer privately and is not ours to
// redistribute.
//
// It is a valid translation unit - each stub returns a defined value and clears its out-params, so
// nothing reads indeterminate memory. The stubs give Blueprints a class with the correct
// reflected API to bind against. The opt-in transfers below are SDK test implementations
// for ordinary whole stacks in standalone PIE.
//
// The constructor keeps its member initialisation, which is plain defaults rather than logic;
// stripping it would leave fields indeterminate instead of merely empty.
// ---------------------------------------------------------------------------------------------

namespace
{
bool PieTransfersEnabled()
{
#if WITH_EDITOR
    static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEInventoryTransfers"));
    return Enabled;
#else
    return false;
#endif
}

struct FPieGridSize
{
    int32 Total = 0;
    int32 Concealed = 0;

    int32 Ordinary() const { return Total - Concealed; }
};

bool PieEquipmentEnabled(const UInventoryComponent& Inventory)
{
#if WITH_EDITOR
    static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEPlayerEquipment"));
    const UWorld* World = Inventory.GetWorld();
    return Enabled && PieTransfersEnabled() && Inventory.IsPlayerInventory && World &&
        World->WorldType == EWorldType::PIE && World->GetNetMode() == NM_Standalone &&
        Inventory.GetOwner() && Inventory.GetOwner()->HasAuthority();
#else
    return false;
#endif
}

int32 EquippedCapacity(const UInventoryComponent& Inventory, FName Property, int64 Base)
{
    for (const auto& Pair : Inventory.WornClothes)
    {
        const FItemData* Row = Inventory.ItemDatabase ? Inventory.ItemDatabase->FindRow<FItemData>(
            Pair.Value.ItemId, TEXT("PIE equipped capacity"), false) : nullptr;
        if (!Row) return 0;
        const float* Value = Row->ItemProperties.Find(Property);
        if (Value)
        {
            if (!FMath::IsFinite(*Value) || FMath::Abs(*Value) > 1000000.f) return 0;
            Base += FMath::RoundToInt(*Value);
        }
    }
    return Base >= 0 && Base <= MAX_int32 ? static_cast<int32>(Base) : 0;
}

int32 PieQuickCount(const UInventoryComponent& Inventory)
{
    if (!PieEquipmentEnabled(Inventory)) return 0;
    return FMath::Min(EquippedCapacity(Inventory, TEXT("QUICK-SLOT"), Inventory.BaseQuickSlotCount), 9);
}

FInventoryGridData QuickCell(const UInventoryComponent& Inventory, int32 Placement)
{
    FInventoryGridData Cell;
    Cell.ObjectData.IndexPlacement = Placement;
    const FGuid* Guid = Inventory.AssignedIndexes.Find(Placement);
    const FInventoryObjectData* Stack = Guid ? Inventory.StoredItems.Find(*Guid) : nullptr;
    if (Guid && Guid->IsValid() && Stack && Stack->StackGuid == *Guid && Stack->IndexPlacement == Placement && Stack->CurStack > 0)
    {
        Cell.ObjectData = *Stack;
        Cell.Occupied = true;
    }
    return Cell;
}

bool IsStandalonePieInventory(const UInventoryComponent& Inventory)
{
    const UWorld* World = Inventory.GetWorld();
    const AActor* Owner = Inventory.GetOwner();
    return PieTransfersEnabled() && World && World->WorldType == EWorldType::PIE &&
        World->GetNetMode() == NM_Standalone && Owner && Owner->HasAuthority();
}

bool IsListenPieStationStock(const UInventoryComponent& Inventory)
{
#if WITH_EDITOR
    static const bool bRequested = FParse::Param(FCommandLine::Get(), TEXT("DDS2PIECoopStationStock"));
    const UWorld* World = Inventory.GetWorld();
    const AActor* Owner = Inventory.GetOwner();
    return bRequested && PieTransfersEnabled() && World && World->WorldType == EWorldType::PIE &&
        World->GetNetMode() == NM_ListenServer && Owner && Owner->HasAuthority() &&
        !Inventory.IsPlayerInventory && !Inventory.UsesClothes;
#else
    return false;
#endif
}

FPieGridSize GetPieGridSize(const UInventoryComponent& Inventory, bool bAllowListenStock = false)
{
    if (!IsStandalonePieInventory(Inventory) && !(bAllowListenStock && IsListenPieStationStock(Inventory)))
    {
        return {};
    }
    if (Inventory.UnboundSize || !Inventory.ItemTypeRestriction.IsNone() ||
        (!Inventory.WornClothes.IsEmpty() && !PieEquipmentEnabled(Inventory)) || !Inventory.ConfigDatabase)
    {
        return {};
    }

    const FContainerConfig* Config = Inventory.ConfigDatabase->FindRow<FContainerConfig>(
        Inventory.InventoryConfig, TEXT("Standalone PIE inventory"), false);
    if (!Config)
    {
        return {};
    }
    const int64 Count = static_cast<int64>(Config->BaseContainerSize) + Inventory.CustomSizeBoost;
    if (Count <= 0 || Count > MAX_int32 ||
        Config->BaseConcealedSlots < 0 || Config->BaseConcealedSlots > Count)
    {
        return {};
    }
    if (PieEquipmentEnabled(Inventory))
    {
        const int32 Total = EquippedCapacity(Inventory, TEXT("SLOT"), Count);
        const int32 Hidden = EquippedCapacity(Inventory, TEXT("SECRET-SLOT"), Config->BaseConcealedSlots);
        if (Hidden > Total) return {};
        return {Total, Hidden};
    }
    return {static_cast<int32>(Count), Config->BaseConcealedSlots};
}

bool IsSlotInGrid(int32 Index, int32 SlotCount)
{
    return Index >= 0 && Index < SlotCount;
}

bool HasConsistentSlots(const UInventoryComponent& Inventory, int32 SlotCount)
{
    if (SlotCount <= 0 || Inventory.StoredItems.Num() != Inventory.AssignedIndexes.Num())
    {
        return false;
    }
    for (const auto& Slot : Inventory.AssignedIndexes)
    {
        const FInventoryObjectData* Item = Inventory.StoredItems.Find(Slot.Value);
        const bool Quick = Slot.Key < 0 && Slot.Key >= -PieQuickCount(Inventory);
        if ((!Quick && !IsSlotInGrid(Slot.Key, SlotCount)) || !Slot.Value.IsValid() || !Item ||
            Item->StackGuid != Slot.Value || Item->IndexPlacement != Slot.Key || Item->CurStack <= 0)
        {
            return false;
        }
    }
    return true;
}

bool HasOrdinaryPayload(const FInventoryObjectData& Item)
{
    return !Item.ItemId.IsNone() && Item.ItemId != TEXT("DYN-SUBSTANCE-PACK") &&
        Item.SubstanceContents.SubstanceID.IsNone() && !Item.SubstanceContents.MixGuid.IsValid() &&
        Item.SubstanceContents.GramAmount == 0.0f && FMath::IsFinite(Item.CurHealth);
}

bool IsPureUnitPiePackage(const FInventoryObjectData& Item)
{
    return Item.ItemId == TEXT("DYN-SUBSTANCE-PACK") && Item.CurStack > 0 && Item.CurHealth == 0.0f &&
        Item.CurUsesLeft == 0 && Item.ItemTimeoutStatus.IsEmpty() && !Item.SubstanceContents.SubstanceID.IsNone() &&
        !Item.SubstanceContents.MixGuid.IsValid() && Item.SubstanceContents.GramAmount == 1.0f;
}

bool IsSinglePurePiePackage(const FInventoryObjectData& Item)
{
    return Item.CurStack == 1 && IsPureUnitPiePackage(Item);
}

int32 FindSinglePiePackageSlot(const UInventoryComponent& Inventory, const FInventoryObjectData& Item)
{
#if WITH_EDITOR
    // The tray checks room before debiting its ingredients and uses -10 for automatic placement.
    // Qualify the observed single 1 g pack without opting other inventory callers into package handling.
    const FFrame* Frame = FFrame::GetThreadLocalTopStackFrame();
    if (!Frame || !Frame->Node || !Frame->Locals || Frame->Node->GetFName() != TEXT("ParsePackageDrugs") ||
        !PieOrdinaryCraft::IsEnabled(Inventory.GetOwner()) || Item.StackGuid.IsValid() || !IsSinglePurePiePackage(Item))
    {
        return INDEX_NONE;
    }
    const auto* Target = FindFProperty<FObjectPropertyBase>(Frame->Node, TEXT("Inventory"));
    const auto* Packages = FindFProperty<FArrayProperty>(Frame->Node, TEXT("Array"));
    if (!Target || !Packages || !Target->HasAnyPropertyFlags(CPF_Parm) || !Packages->HasAnyPropertyFlags(CPF_Parm) ||
        Target->GetObjectPropertyValue_InContainer(Frame->Locals) != &Inventory)
    {
        return INDEX_NONE;
    }
    const FOutParmRec* PackageArgument = Frame->OutParms;
    while (PackageArgument && PackageArgument->Property != Packages)
    {
        PackageArgument = PackageArgument->NextOutParm;
    }
    if (!PackageArgument || FScriptArrayHelper(Packages, PackageArgument->PropAddr).Num() != 1)
    {
        return INDEX_NONE;
    }
    const FPieGridSize Grid = GetPieGridSize(Inventory);
    if (HasConsistentSlots(Inventory, Grid.Total))
    {
        for (int32 Index = 0; Index < Grid.Ordinary(); ++Index)
        {
            if (!Inventory.AssignedIndexes.Contains(Index))
            {
                return Index;
            }
        }
    }
#endif
    return INDEX_NONE;
}

bool CanDebitPieSalePackage(const UInventoryComponent& Inventory, FGuid StackGuid, int32 Quantity)
{
#if WITH_EDITOR
    const FFrame* Frame = FFrame::GetThreadLocalTopStackFrame();
    if (!Frame || !Frame->Node ||
        !Inventory.IsPlayerInventory || !PieOrdinaryCraft::IsEnabled(Inventory.GetOwner()) || Quantity <= 0)
    {
        return false;
    }
    const AController* Controller = Cast<AController>(Frame->Object);
    const FInventoryObjectData* Package = Inventory.StoredItems.Find(StackGuid);
    const FPieGridSize Grid = GetPieGridSize(Inventory);
    const bool bInfluencer = Frame->Node->GetFName() == TEXT("ProcessPackageDelivery") &&
        Controller && Controller->GetPawn() == Inventory.GetOwner();
    const FFrame* SaleEvent = Frame->PreviousFrame;
    const bool bClient = Frame->Node->GetFName() == TEXT("ExecuteUbergraph_BP_PlayerCharacter") &&
        Frame->Object == Inventory.GetOwner() && SaleEvent && SaleEvent->Object == Frame->Object &&
        SaleEvent->Node && SaleEvent->Node->GetFName() == TEXT("ServerConfirmTransaction");
    return Package && ((bInfluencer && Quantity == 1 && IsSinglePurePiePackage(*Package)) ||
        (bClient && Quantity <= Package->CurStack && IsPureUnitPiePackage(*Package))) &&
        IsSlotInGrid(Package->IndexPlacement, Grid.Ordinary()) &&
        Inventory.AssignedIndexes.FindRef(Package->IndexPlacement) == StackGuid && HasConsistentSlots(Inventory, Grid.Total);
#else
    return false;
#endif
}

const FItemData* FindOrdinaryItem(const UInventoryComponent& Inventory, const FInventoryObjectData& Item)
{
    if (!Inventory.ItemDatabase || !HasOrdinaryPayload(Item))
    {
        return nullptr;
    }
    const FItemData* Row = Inventory.ItemDatabase->FindRow<FItemData>(
        Item.ItemId, TEXT("Standalone PIE inventory"), false);
    return Row && Row->ItemCategory != EItemCategory::Keys && Row->InventoryMaxStack > 0 ? Row : nullptr;
}

bool IsPieUnitCash(const UInventoryComponent& Inventory, FName Currency, const FInventoryObjectData& Stack)
{
    const FName* Small = Inventory.CurrencySmallMap.Find(Currency);
    const FName* Large = Inventory.CurrencyLargeMap.Find(Currency);
    if ((!Small || Stack.ItemId != *Small) && (!Large || Stack.ItemId != *Large))
    {
        return false;
    }
    const FItemData* Row = FindOrdinaryItem(Inventory, Stack);
    return Row && Row->ItemCategory == EItemCategory::Money && Row->ValueCurrency == Currency &&
        Row->ValuePerPiece == 1;
}

bool IsSameStackPayload(const FInventoryObjectData& Left, const FInventoryObjectData& Right)
{
    return Left.ItemId == Right.ItemId && Left.CurHealth == Right.CurHealth &&
        Left.CurUsesLeft == Right.CurUsesLeft && Left.ItemTimeoutStatus == Right.ItemTimeoutStatus &&
        Left.SubstanceContents.SubstanceID == Right.SubstanceContents.SubstanceID &&
        Left.SubstanceContents.MixGuid == Right.SubstanceContents.MixGuid &&
        Left.SubstanceContents.GramAmount == Right.SubstanceContents.GramAmount;
}

bool FitsOrdinaryStack(const UInventoryComponent& Inventory, const FInventoryObjectData& Item)
{
    const FItemData* Row = FindOrdinaryItem(Inventory, Item);
    return Row && Item.CurStack > 0 && Item.CurStack <= Row->InventoryMaxStack;
}

const FItemData* FindPieItemRow(const UInventoryComponent& Inventory, FName ItemId)
{
    const UDataTable* Database = Inventory.ItemDatabase;
    return IsStandalonePieInventory(Inventory) && Database && !ItemId.IsNone() &&
        Database->GetRowStruct() == FItemData::StaticStruct()
        ? Database->FindRow<FItemData>(ItemId, TEXT("PIE inventory item"), false) : nullptr;
}

bool ApplyPieDamage(FInventoryObjectData* Item, float Damage)
{
    if (!Item || !FMath::IsFinite(Damage) || Damage <= 0.0f ||
        !FMath::IsFinite(Item->CurHealth) || Item->CurHealth <= 0.0f)
    {
        return false;
    }
    Item->CurHealth = FMath::Max(0.0f, Item->CurHealth - Damage);
    return true;
}

bool ReadInventoryInteger(const FJsonObject& Object, const TCHAR* Name, int32& Value)
{
    double Number = 0.0;
    if (!Object.TryGetNumberField(Name, Number) || !FMath::IsFinite(Number) ||
        Number < MIN_int32 || Number > MAX_int32 || FMath::TruncToDouble(Number) != Number)
    {
        return false;
    }
    Value = static_cast<int32>(Number);
    return true;
}

const FItemData* NewStockPayload(const UInventoryComponent& Inventory, FName Id,
    const FString& Timeout, FInventoryObjectData& Item)
{
    Item.ItemId = Id;
    const FItemData* Row = FindOrdinaryItem(Inventory, Item);
    if (!Row)
    {
        return nullptr;
    }
    if (const auto* Table = Inventory.ItemConvertionDatabase)
    {
        if (Table->GetRowStruct() != FAutoItemConvertion::StaticStruct())
        {
            return nullptr;
        }
        const auto* Conversion = Table->FindRow<FAutoItemConvertion>(Id, TEXT("Standalone PIE stock"), false);
        if (Conversion && Conversion->InstantItemConvertion)
        {
            return nullptr;
        }
    }
    Item.CurHealth = Row->InventoryMaxHealth;
    Item.CurUsesLeft = Row->InventoryMaxUses;
    Item.ItemTimeoutStatus = Timeout;
    Item.SubstanceContents = Row->DefaultSubContents;
    return HasOrdinaryPayload(Item) ? Row : nullptr;
}

int64 PieCashCapacity(const UInventoryComponent& Inventory, const FPieGridSize& Grid,
    const FInventoryObjectData& Cash, int32 StackLimit, int32 ReleasedSlot = INDEX_NONE)
{
    int64 Capacity = 0;
    for (int32 Index = 0; Index < Grid.Ordinary(); ++Index)
    {
        const FGuid* Guid = Inventory.AssignedIndexes.Find(Index);
        if (!Guid || Index == ReleasedSlot)
        {
            Capacity += StackLimit;
        }
        else
        {
            const FInventoryObjectData& Stack = Inventory.StoredItems.FindChecked(*Guid);
            if (IsSameStackPayload(Stack, Cash))
            {
                Capacity += FMath::Max(0, StackLimit - Stack.CurStack);
            }
        }
    }
    return Capacity;
}

struct FClothesChange
{
    explicit FClothesChange(const UInventoryComponent& Inventory)
        : Clothes(Inventory.WornClothes), Items(Inventory.StoredItems), Indexes(Inventory.AssignedIndexes)
    {
    }

    TMap<FName, FInventoryObjectData> Clothes;
    TMap<FGuid, FInventoryObjectData> Items;
    TMap<int32, FGuid> Indexes;

    bool Fit(UInventoryComponent& Inventory, const FPieGridSize& Before,
        const FInventoryObjectData* Returned = nullptr, int32 ReturnIndex = INDEX_NONE)
    {
        FPieGridSize After;
        int32 QuickSlots;
        {
            TGuardValue<TMap<FName, FInventoryObjectData>> Guard(Inventory.WornClothes, Clothes);
            After = GetPieGridSize(Inventory);
            QuickSlots = PieQuickCount(Inventory);
        }
        if (After.Total <= 0)
        {
            return false;
        }
        TMap<int32, FGuid> Next;
        if (Returned)
        {
            if (!Returned->StackGuid.IsValid() || Items.Contains(Returned->StackGuid) ||
                !IsSlotInGrid(ReturnIndex, After.Ordinary()))
            {
                return false;
            }
            FInventoryObjectData Item = *Returned;
            Item.IndexPlacement = ReturnIndex;
            Next.Add(ReturnIndex, Item.StackGuid);
            Items.Add(Item.StackGuid, Item);
        }

        TArray<int32> OldIndexes;
        Indexes.GetKeys(OldIndexes);
        OldIndexes.Sort();
        TArray<FGuid> Relocate;
        for (int32 Index : OldIndexes)
        {
            const FGuid Guid = Indexes.FindChecked(Index);
            int32 Target = Index;
            if (Index >= Before.Ordinary())
            {
                const int32 ConcealedIndex = Index - Before.Ordinary();
                if (ConcealedIndex >= After.Concealed)
                {
                    return false;
                }
                Target = After.Ordinary() + ConcealedIndex;
            }
            else if (Index < -QuickSlots || Index >= After.Ordinary() || Next.Contains(Index))
            {
                Relocate.Add(Guid);
                continue;
            }
            Next.Add(Target, Guid);
            Items.FindChecked(Guid).IndexPlacement = Target;
        }

        int32 FreeIndex = 0;
        for (const FGuid& Guid : Relocate)
        {
            while (FreeIndex < After.Ordinary() && Next.Contains(FreeIndex))
            {
                ++FreeIndex;
            }
            if (FreeIndex == After.Ordinary())
            {
                return false;
            }
            Next.Add(FreeIndex, Guid);
            Items.FindChecked(Guid).IndexPlacement = FreeIndex;
        }
        Indexes = MoveTemp(Next);
        return true;
    }

    void Commit(UInventoryComponent& Inventory, bool Notify)
    {
        Inventory.WornClothes = MoveTemp(Clothes);
        Inventory.StoredItems = MoveTemp(Items);
        Inventory.AssignedIndexes = MoveTemp(Indexes);
        if (Notify)
        {
            Inventory.ClothesUpdated();
            Inventory.InventoryUpdated();
            Inventory.QuickSlotsUpdated();
        }
    }
};

struct FOrdinaryMigration
{
    UInventoryComponent* Source = nullptr;
    UInventoryComponent* Target = nullptr;
    const FInventoryGridData* Drag = nullptr;
};

FOrdinaryMigration ReadOrdinaryMigration()
{
#if WITH_EDITOR
    static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEOrdinaryStackSplits"));
    if (!Enabled || !PieTransfersEnabled())
    {
        return {};
    }
    // The cooked migration calls the native functions synchronously. Use its
    // public parameters to identify that caller without storing pending debits.
    const FFrame* Frame = FFrame::GetThreadLocalTopStackFrame();
    if (!Frame || !Frame->Node || Frame->Node->GetFName() != TEXT("MigrateItem") || !Frame->Locals)
    {
        return {};
    }
    const auto* Source = FindFProperty<FObjectPropertyBase>(Frame->Node, TEXT("SourceInventory"));
    const auto* Target = FindFProperty<FObjectPropertyBase>(Frame->Node, TEXT("TargetInventory"));
    const auto* Drag = FindFProperty<FStructProperty>(Frame->Node, TEXT("GridData"));
    if (!Source || !Target || !Drag || Drag->Struct != FInventoryGridData::StaticStruct() ||
        !Source->HasAnyPropertyFlags(CPF_Parm) || !Target->HasAnyPropertyFlags(CPF_Parm) ||
        !Drag->HasAnyPropertyFlags(CPF_Parm))
    {
        return {};
    }
    UInventoryComponent* From = Cast<UInventoryComponent>(Source->GetObjectPropertyValue_InContainer(Frame->Locals));
    UInventoryComponent* To = Cast<UInventoryComponent>(Target->GetObjectPropertyValue_InContainer(Frame->Locals));
    if (!From || !To || !From->GetWorld() || From->GetWorld() != To->GetWorld() ||
        GetPieGridSize(*From).Total == 0 || GetPieGridSize(*To).Total == 0)
    {
        return {};
    }
    return {From, To, Drag->ContainerPtrToValuePtr<FInventoryGridData>(Frame->Locals)};
#else
    return {};
#endif
}
}

UInventoryComponent::UInventoryComponent(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->BaseQuickSlotCount = 0;
    this->IsPlayerInventory = false;
    this->UsesClothes = false;
    this->UnboundSize = false;
    this->ClothesSlotDT = NULL;
    this->SpecialSlotsDT = NULL;
    this->ItemDatabase = NULL;
    this->ConfigDatabase = NULL;
    this->PropertyDatabase = NULL;
    this->ItemConvertionDatabase = NULL;
    this->CustomSizeBoost = 0;
    PrimaryComponentTick.bCanEverTick = true;
}

void UInventoryComponent::AddNewItem(FName ItemId, int32 Quantity, bool CheckOnly, const FString& TimeoutStatus, int32& Leftover)
{
    Leftover = 0;
    if (!IsStandalonePieInventory(*this) && !IsListenPieStationStock(*this))
    {
        return;
    }

    Leftover = FMath::Max(Quantity, 0);
    const FPieGridSize Grid = GetPieGridSize(*this, true);
    if (Quantity <= 0 || IsPlayerInventory || !HasConsistentSlots(*this, Grid.Total))
    {
        return;
    }

    FInventoryObjectData NewStack;
    const FItemData* Row = NewStockPayload(*this, ItemId, TimeoutStatus, NewStack);
    if (!Row)
    {
        return;
    }

    // Fill compatible stacks first, then allocate free ordinary cells.
    for (int32 Index = 0; Index < Grid.Ordinary() && Leftover > 0; ++Index)
    {
        const FGuid* Guid = AssignedIndexes.Find(Index);
        if (!Guid)
        {
            continue;
        }
        FInventoryObjectData& Stack = StoredItems.FindChecked(*Guid);
        if (Stack.CurStack < Row->InventoryMaxStack && IsSameStackPayload(Stack, NewStack))
        {
            const int32 Added = FMath::Min(Leftover, Row->InventoryMaxStack - Stack.CurStack);
            Leftover -= Added;
            if (!CheckOnly)
            {
                Stack.CurStack += Added;
            }
        }
    }
    for (int32 Index = 0; Index < Grid.Ordinary() && Leftover > 0; ++Index)
    {
        if (AssignedIndexes.Contains(Index))
        {
            continue;
        }
        const int32 Added = FMath::Min(Leftover, Row->InventoryMaxStack);
        Leftover -= Added;
        if (!CheckOnly)
        {
            NewStack.StackGuid = FGuid::NewGuid();
            NewStack.IndexPlacement = Index;
            NewStack.CurStack = Added;
            StoredItems.Add(NewStack.StackGuid, NewStack);
            AssignedIndexes.Add(Index, NewStack.StackGuid);
        }
    }

    if (!CheckOnly && Leftover < Quantity && !BlockInventoryUpdate)
    {
        InventoryUpdated();
        ItemAdded(ItemId, Quantity - Leftover);
    }
}

void UInventoryComponent::AddNewItemArray(TArray<FName> ItemIds, TArray<int32> Quantities)
{
    if (!IsStandalonePieInventory(*this) || ItemIds.Num() != Quantities.Num())
    {
        return;
    }

    for (int32 Index = 0; Index < ItemIds.Num(); ++Index)
    {
        int32 Leftover = 0;
        AddNewItem(ItemIds[Index], Quantities[Index], false, FString(), Leftover);
    }
}

void UInventoryComponent::AddSpecificItem(FInventoryObjectData InventoryData, bool CheckOnly, int32& Leftover, int32 Quantity, int32 IndexOverride)
{
    Leftover = 0;
    if (!IsStandalonePieInventory(*this))
    {
        return;
    }

    Leftover = Quantity;
    if (IndexOverride == -10 && Quantity == 1 && InventoryData.ItemId == TEXT("DYN-SUBSTANCE-PACK"))
    {
        const int32 PackageSlot = FindSinglePiePackageSlot(*this, InventoryData);
        if (PackageSlot == INDEX_NONE)
        {
            return;
        }
        if (!CheckOnly)
        {
            InventoryData.StackGuid = FGuid::NewGuid();
            InventoryData.IndexPlacement = PackageSlot;
            StoredItems.Add(InventoryData.StackGuid, InventoryData);
            AssignedIndexes.Add(PackageSlot, InventoryData.StackGuid);
            if (!BlockInventoryUpdate)
            {
                InventoryUpdated();
                ItemAdded(InventoryData.ItemId, Quantity);
            }
        }
        Leftover = 0;
        return;
    }
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (Quantity <= 0 || InventoryData.CurStack != Quantity || !IsSlotInGrid(IndexOverride, Grid.Ordinary()) ||
        !HasConsistentSlots(*this, Grid.Total))
    {
        return;
    }
    const FItemData* Row = FindOrdinaryItem(*this, InventoryData);
    if (!Row || Quantity > Row->InventoryMaxStack)
    {
        return;
    }


    // The cooked widget adds the garment before asking to remove it from the slot.
    // For a drop into the same inventory, commit both changes together.
    if (PieEquipmentEnabled(*this) && InventoryData.StackGuid.IsValid())
    {
        for (const auto& Pair : WornClothes)
        {
            const auto& Worn = Pair.Value;
            if (Worn.StackGuid != InventoryData.StackGuid)
            {
                continue;
            }
            if (Quantity != 1 || Worn.CurStack != 1 || AssignedIndexes.Contains(IndexOverride) ||
                !IsSameStackPayload(Worn, InventoryData))
            {
                return;
            }
            FClothesChange Change(*this);
            Change.Clothes.Remove(Pair.Key);
            if (Change.Fit(*this, Grid, &Worn, IndexOverride))
            {
                Leftover = 0;
                if (!CheckOnly)
                {
                    Change.Commit(*this, !BlockInventoryUpdate);
                }
            }
            return;
        }
    }

    const FOrdinaryMigration Migration = ReadOrdinaryMigration();
    const bool Transfer = !CheckOnly && Migration.Target == this;
    const FGuid SourceGuid = InventoryData.StackGuid;
    int32 SourceIndex = INDEX_NONE;
    int32 Remaining = 0;
    if (Transfer)
    {
        const FPieGridSize FromGrid = GetPieGridSize(*Migration.Source);
        const FInventoryObjectData* Source = Migration.Source->StoredItems.Find(SourceGuid);
        if (Migration.Drag->ObjectData.StackGuid != SourceGuid ||
            Migration.Drag->ObjectData.CurStack != Quantity || !Source || Source->CurStack < Quantity ||
            !IsSlotInGrid(Source->IndexPlacement, FromGrid.Ordinary()) ||
            !HasConsistentSlots(*Migration.Source, FromGrid.Total) ||
            !IsSameStackPayload(*Source, InventoryData) ||
            (Migration.Source == this && Source->IndexPlacement == IndexOverride))
        {
            return;
        }
        SourceIndex = Source->IndexPlacement;
        Remaining = Source->CurStack - Quantity;
    }

    if (const FGuid* TargetGuid = AssignedIndexes.Find(IndexOverride))
    {
        FInventoryObjectData& Target = StoredItems.FindChecked(*TargetGuid);
        if (!IsSameStackPayload(Target, InventoryData) || Target.CurStack > Row->InventoryMaxStack - Quantity)
        {
            return;
        }
        if (!CheckOnly)
        {
            Target.CurStack += Quantity;
        }
    }
    else if (!CheckOnly)
    {
        InventoryData.StackGuid = FGuid::NewGuid();
        InventoryData.IndexPlacement = IndexOverride;
        StoredItems.Add(InventoryData.StackGuid, InventoryData);
        AssignedIndexes.Add(IndexOverride, InventoryData.StackGuid);
    }

    if (Transfer)
    {
        // Commit both maps before notifying either inventory. The cooked
        // follow-up debit is redundant, even when the source is the same grid.
        if (Remaining == 0)
        {
            Migration.Source->StoredItems.Remove(SourceGuid);
            Migration.Source->AssignedIndexes.Remove(SourceIndex);
        }
        else
        {
            Migration.Source->StoredItems.FindChecked(SourceGuid).CurStack = Remaining;
        }
        if (Migration.Source != this && !Migration.Source->BlockInventoryUpdate)
        {
            Migration.Source->InventoryUpdated();
            Migration.Source->ItemRemoved(InventoryData.ItemId, Quantity);
        }
    }
    Leftover = 0;
    if (!CheckOnly && !BlockInventoryUpdate)
    {
        InventoryUpdated();
        if (!Transfer || Migration.Source != this)
        {
            ItemAdded(InventoryData.ItemId, Quantity);
        }
    }
}

FItemData UInventoryComponent::GetDynamicPackageMeta(FInventoryObjectData ObjectData)
{
#if WITH_EDITOR
    if (!IsStandalonePieInventory(*this) || ObjectData.ItemId != TEXT("DYN-SUBSTANCE-PACK") ||
        !FMath::IsFinite(ObjectData.SubstanceContents.GramAmount) || ObjectData.SubstanceContents.GramAmount <= 0.0f)
    {
        return {};
    }

    UObject* Library = LoadObject<UObject>(nullptr,
        TEXT("/Game/Blueprints/Libraries/BlueprintHelpersLib.Default__BlueprintHelpersLib_C"));
    UFunction* Generate = Library ? Library->FindFunction(TEXT("GenSubstancePackageMeta")) : nullptr;
    if (!Generate)
    {
        return {};
    }
    const auto* Input = FindFProperty<FStructProperty>(Generate, TEXT("ObjectData"));
    const auto* Result = FindFProperty<FStructProperty>(Generate, TEXT("OutItemMeta"));
    const auto* Success = FindFProperty<FBoolProperty>(Generate, TEXT("Success"));
    const auto* PC = FindFProperty<FObjectPropertyBase>(Generate, TEXT("PC"));
    const auto* Context = FindFProperty<FObjectPropertyBase>(Generate, TEXT("__WorldContext"));
    if (!Input || Input->Struct != FInventoryObjectData::StaticStruct() ||
        !Result || Result->Struct != FItemData::StaticStruct() || !Success || !PC || !Context)
    {
        return {};
    }
    FStructOnScope Params(Generate);
    uint8* Data = Params.GetStructMemory();
    Input->CopyCompleteValue(Input->ContainerPtrToValuePtr<void>(Data), &ObjectData);
    PC->SetObjectPropertyValue_InContainer(Data, UGameplayStatics::GetPlayerController(this, 0));
    Context->SetObjectPropertyValue_InContainer(Data, this);
    Library->ProcessEvent(Generate, Data);
    if (Success->GetPropertyValue_InContainer(Data))
    {
        return *Result->ContainerPtrToValuePtr<FItemData>(Data);
    }
#endif
    return {};
}

FString UInventoryComponent::CreateInventoryContentString(const TArray<FInventoryObjectData>& InventoryData)
{
    if (!IsStandalonePieInventory(*this))
    {
        return {};
    }
    FString Result;
    auto Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Result);
    Writer->WriteArrayStart();
    for (const FInventoryObjectData& Item : InventoryData)
    {
        if (!FMath::IsFinite(Item.CurHealth) || !FMath::IsFinite(Item.SubstanceContents.GramAmount))
        {
            return {};
        }
        Writer->WriteObjectStart();
        Writer->WriteValue(TEXT("ItemID"), Item.ItemId.ToString());
        Writer->WriteValue(TEXT("StackGuid"), Item.StackGuid.ToString(EGuidFormats::Digits));
        Writer->WriteValue(TEXT("IndexPlacement"), Item.IndexPlacement);
        Writer->WriteValue(TEXT("CurStack"), Item.CurStack);
        Writer->WriteValue(TEXT("CurUsesLeft"), Item.CurUsesLeft);
        Writer->WriteValue(TEXT("TimeoutStatus"), Item.ItemTimeoutStatus);
        Writer->WriteValue(TEXT("CurHealth"), Item.CurHealth);
        Writer->WriteObjectStart(TEXT("SubstanceContents"));
        Writer->WriteValue(TEXT("SubstanceID"), Item.SubstanceContents.SubstanceID.ToString());
        Writer->WriteValue(TEXT("MixGuid"), Item.SubstanceContents.MixGuid.ToString(EGuidFormats::Digits));
        Writer->WriteValue(TEXT("GramAmount"), Item.SubstanceContents.GramAmount);
        Writer->WriteObjectEnd();
        Writer->WriteObjectEnd();
    }
    Writer->WriteArrayEnd();
    if (!Writer->Close())
    {
        return {};
    }
    // Packed inventory strings use a literal pipe between their JSON sections.
    Result.ReplaceInline(TEXT("|"), TEXT("\\u007c"));
    return Result;
}

TArray<FInventoryObjectData> UInventoryComponent::DecodeInventoryContentString(const FString& JsonString)
{
    TArray<TSharedPtr<FJsonValue>> Rows;
    TArray<FInventoryObjectData> Result;
    if (!IsStandalonePieInventory(*this) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonString), Rows))
    {
        return Result;
    }
    Result.Reserve(Rows.Num());
    for (const auto& Row : Rows)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        const TSharedPtr<FJsonObject>* Substance = nullptr;
        FInventoryObjectData Item;
        FString ItemId, SubstanceId, StackGuid, MixGuid;
        double Health = 0.0;
        double Grams = 0.0;
        if (!Row || !Row->TryGetObject(Object) || !Object || !Object->IsValid() ||
            !(*Object)->TryGetStringField(TEXT("ItemID"), ItemId) || ItemId.Len() >= NAME_SIZE ||
            !(*Object)->TryGetStringField(TEXT("StackGuid"), StackGuid) || !FGuid::Parse(StackGuid, Item.StackGuid) ||
            !ReadInventoryInteger(**Object, TEXT("IndexPlacement"), Item.IndexPlacement) ||
            !ReadInventoryInteger(**Object, TEXT("CurStack"), Item.CurStack) ||
            !ReadInventoryInteger(**Object, TEXT("CurUsesLeft"), Item.CurUsesLeft) ||
            !(*Object)->TryGetStringField(TEXT("TimeoutStatus"), Item.ItemTimeoutStatus) ||
            !(*Object)->TryGetNumberField(TEXT("CurHealth"), Health) || !FMath::IsFinite(Health) || FMath::Abs(Health) > MAX_flt ||
            !(*Object)->TryGetObjectField(TEXT("SubstanceContents"), Substance) || !Substance || !Substance->IsValid() ||
            !(*Substance)->TryGetStringField(TEXT("SubstanceID"), SubstanceId) || SubstanceId.Len() >= NAME_SIZE ||
            !(*Substance)->TryGetStringField(TEXT("MixGuid"), MixGuid) || !FGuid::Parse(MixGuid, Item.SubstanceContents.MixGuid) ||
            !(*Substance)->TryGetNumberField(TEXT("GramAmount"), Grams) || !FMath::IsFinite(Grams) || FMath::Abs(Grams) > MAX_flt)
        {
            return {};
        }
        Item.ItemId = FName(*ItemId);
        Item.CurHealth = static_cast<float>(Health);
        Item.SubstanceContents.SubstanceID = FName(*SubstanceId);
        Item.SubstanceContents.GramAmount = static_cast<float>(Grams);
        Result.Add(MoveTemp(Item));
    }
    return Result;
}

void UInventoryComponent::AddMoney(FName CurrencyID, EMoneyDenomination Denomination, int32 Quantity)
{
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !IsPlayerInventory || Quantity <= 0 ||
        (Denomination != EMoneyDenomination::Small && Denomination != EMoneyDenomination::Large))
    {
        return;
    }
    const auto& CurrencyMap = Denomination == EMoneyDenomination::Small ? CurrencySmallMap : CurrencyLargeMap;
    const FName* ItemId = CurrencyMap.Find(CurrencyID);
    const FPieGridSize Grid = GetPieGridSize(*this);
    FInventoryObjectData Cash;
    const FItemData* Row = ItemId ? NewStockPayload(*this, *ItemId, FString(), Cash) : nullptr;
    if (!Row || !IsPieUnitCash(*this, CurrencyID, Cash) || !HasConsistentSlots(*this, Grid.Total) ||
        PieCashCapacity(*this, Grid, Cash, Row->InventoryMaxStack) < Quantity)
    {
        return;
    }

    int32 Remaining = Quantity;
    for (int32 Index = 0; Index < Grid.Ordinary() && Remaining > 0; ++Index)
    {
        if (const FGuid* Guid = AssignedIndexes.Find(Index))
        {
            FInventoryObjectData& Stack = StoredItems.FindChecked(*Guid);
            if (IsSameStackPayload(Stack, Cash))
            {
                const int32 Added = FMath::Min(Remaining, FMath::Max(0, Row->InventoryMaxStack - Stack.CurStack));
                Stack.CurStack += Added;
                Remaining -= Added;
            }
        }
    }
    for (int32 Index = 0; Index < Grid.Ordinary() && Remaining > 0; ++Index)
    {
        if (!AssignedIndexes.Contains(Index))
        {
            Cash.IndexPlacement = Index;
            Cash.StackGuid = FGuid::NewGuid();
            Cash.CurStack = FMath::Min(Remaining, Row->InventoryMaxStack);
            StoredItems.Add(Cash.StackGuid, Cash);
            AssignedIndexes.Add(Index, Cash.StackGuid);
            Remaining -= Cash.CurStack;
        }
    }
    if (!BlockInventoryUpdate)
    {
        InventoryUpdated();
        ItemAdded(*ItemId, Quantity);
    }
}

int32 UInventoryComponent::CountPlayerMoney(FName CurrencyID)
{
    if (!IsPlayerInventory || CurrencyID.IsNone() || !PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return 0;
    }
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (!HasConsistentSlots(*this, Grid.Total))
    {
        return 0;
    }
    int64 Total = 0;
    for (const auto& Slot : AssignedIndexes)
    {
        if (IsSlotInGrid(Slot.Key, Grid.Ordinary()))
        {
            const FInventoryObjectData& Stack = StoredItems.FindChecked(Slot.Value);
            if (IsPieUnitCash(*this, CurrencyID, Stack))
            {
                Total += Stack.CurStack;
            }
        }
    }
    return static_cast<int32>(FMath::Min<int64>(Total, MAX_int32));
}

void UInventoryComponent::ChargePlayerMoney(FName CurrencyID, int32 Quantity)
{
    if (Quantity <= 0 || CountPlayerMoney(CurrencyID) < Quantity)
    {
        return;
    }
    TArray<int32> Positions;
    AssignedIndexes.GetKeys(Positions);
    Positions.Sort();
    const int32 Ordinary = GetPieGridSize(*this).Ordinary();
    for (const int32 Position : Positions)
    {
        if (!IsSlotInGrid(Position, Ordinary))
        {
            continue;
        }
        const FGuid Guid = AssignedIndexes.FindChecked(Position);
        FInventoryObjectData& Stack = StoredItems.FindChecked(Guid);
        if (IsPieUnitCash(*this, CurrencyID, Stack))
        {
            const int32 Debited = FMath::Min(Quantity, Stack.CurStack);
            Stack.CurStack -= Debited;
            Quantity -= Debited;
            if (Stack.CurStack == 0)
            {
                StoredItems.Remove(Guid);
                AssignedIndexes.Remove(Position);
            }
            if (Quantity == 0)
            {
                break;
            }
        }
    }
    if (!BlockInventoryUpdate)
    {
        InventoryUpdated();
    }
}

void UInventoryComponent::CountItems(FName ItemId, FName ItemSpecialType, bool SumAmounts, int32& OutNumber)
{
    OutNumber = 0;
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || (ItemId.IsNone() && ItemSpecialType.IsNone()) ||
        !HasConsistentSlots(*this, Grid.Total))
    {
        return;
    }
    int64 Total = 0;
    for (const auto& Entry : StoredItems)
    {
        const FInventoryObjectData& Stack = Entry.Value;
        if (const FItemData* Row = FindOrdinaryItem(*this, Stack))
        {
            if ((!ItemId.IsNone() && Stack.ItemId == ItemId) ||
                (!ItemSpecialType.IsNone() && Row->ItemSpecialType == ItemSpecialType))
            {
                Total += static_cast<int64>(Stack.CurStack) *
                    (SumAmounts ? FMath::Max(0, Stack.CurUsesLeft) : 1);
                if (Total >= MAX_int32)
                {
                    OutNumber = MAX_int32;
                    return;
                }
            }
        }
    }
    OutNumber = static_cast<int32>(Total);
}

bool UInventoryComponent::CheckIndexOccupied(int32 IndexToCheck)
{
    const int32 Slots = GetPieGridSize(*this).Total;
    return IsSlotInGrid(IndexToCheck, Slots) && HasConsistentSlots(*this, Slots) &&
        AssignedIndexes.Contains(IndexToCheck);
}

void UInventoryComponent::MoveItem(FGuid ItemToMove, int32 TargetIndex, int32 MoveQuantity, bool& CanMove, int32& StackLeft)
{
    CanMove = false;
    StackLeft = 0;
    if (!IsStandalonePieInventory(*this))
    {
        return;
    }
    StackLeft = MoveQuantity;
    const FPieGridSize Grid = GetPieGridSize(*this);
    FInventoryObjectData* SourceStack = StoredItems.Find(ItemToMove);
    if (!SourceStack || SourceStack->CurStack != MoveQuantity ||
        !IsSlotInGrid(TargetIndex, Grid.Ordinary()) || !CheckStackQuantityExists(ItemToMove, MoveQuantity))
    {
        return;
    }

    FInventoryObjectData& Source = *SourceStack;
    const int32 SourceIndex = Source.IndexPlacement;
    if (SourceIndex != TargetIndex)
    {
        if (const FGuid* TargetGuid = AssignedIndexes.Find(TargetIndex))
        {
            FInventoryObjectData& Target = StoredItems.FindChecked(*TargetGuid);
            const FItemData* Row = FindOrdinaryItem(*this, Source);
            if (!Row || !IsSameStackPayload(Target, Source) ||
                Target.CurStack > Row->InventoryMaxStack - MoveQuantity)
            {
                return;
            }
            Target.CurStack += MoveQuantity;
            StoredItems.Remove(ItemToMove);
        }
        else
        {
            Source.IndexPlacement = TargetIndex;
            AssignedIndexes.Add(TargetIndex, ItemToMove);
        }
        AssignedIndexes.Remove(SourceIndex);
        if (!BlockInventoryUpdate)
        {
            InventoryUpdated();
        }
    }
    StackLeft = 0;
    CanMove = true;
}

bool UInventoryComponent::RemoveStack(FGuid StackGuid)
{
    const FInventoryObjectData* Source = StoredItems.Find(StackGuid);
    if (!Source || !PieEquipmentEnabled(*this) || Source->CurStack != 1) return false;
    const FItemData* Row = FindOrdinaryItem(*this, *Source);
    if (!Row || Row->ItemCategory != EItemCategory::Clothes) return false;

    // Both cooked clothing routes record the destination payload before removing the source.
    const FInventoryObjectData* Equipped = WornClothes.Find(Row->ItemSpecialType);
    if (Equipped && Equipped->StackGuid == StackGuid && Equipped->ItemId == Source->ItemId)
    {
        return RemoveStackQuantity(StackGuid, Source->CurStack);
    }
#if WITH_EDITOR
    const FFrame* Frame = FFrame::GetThreadLocalTopStackFrame();
    if (!Frame || Frame->Object != GetOwner() || !Frame->Node ||
        Frame->Node->GetFName() != TEXT("ExecuteUbergraph_BP_PlayerCharacter"))
    {
        return false;
    }
    const auto* Property = FindFProperty<FStructProperty>(Frame->Object->GetClass(), TEXT("MemCollectionCloth"));
    const auto* Collection = Property && Property->Struct == FInventoryObjectData::StaticStruct()
        ? Property->ContainerPtrToValuePtr<FInventoryObjectData>(Frame->Object) : nullptr;
    if (!Collection || Collection->StackGuid != StackGuid || !IsSameStackPayload(*Collection, *Source))
    {
        return false;
    }
    return RemoveStackQuantity(StackGuid, Source->CurStack);
#else
    return false;
#endif
}

bool UInventoryComponent::SwitchStacks(FGuid Stack01, FGuid Stack02)
{
    const FPieGridSize Grid = GetPieGridSize(*this);
    FInventoryObjectData* First = StoredItems.Find(Stack01);
    FInventoryObjectData* Second = StoredItems.Find(Stack02);
    if (Stack01 == Stack02 || !First || !Second || !HasConsistentSlots(*this, Grid.Total) ||
        !IsSlotInGrid(First->IndexPlacement, Grid.Ordinary()) ||
        !IsSlotInGrid(Second->IndexPlacement, Grid.Ordinary()) ||
        !FindOrdinaryItem(*this, *First) || !FindOrdinaryItem(*this, *Second))
    {
        return false;
    }
    Swap(First->IndexPlacement, Second->IndexPlacement);
    AssignedIndexes.FindChecked(First->IndexPlacement) = Stack01;
    AssignedIndexes.FindChecked(Second->IndexPlacement) = Stack02;
    if (!BlockInventoryUpdate)
    {
        InventoryUpdated();
    }
    return true;
}

bool UInventoryComponent::RemoveStackQuantity(FGuid StackGuid, int32 Quantity)
{
    const FOrdinaryMigration Migration = ReadOrdinaryMigration();
    if (Migration.Source == this && Migration.Drag->ObjectData.StackGuid == StackGuid)
    {
        // A cooked migration already committed both sides or refused both.
        return false;
    }
    if (!CheckStackQuantityExists(StackGuid, Quantity) && !CanDebitPieSalePackage(*this, StackGuid, Quantity))
    {
        return false;
    }
    FInventoryObjectData& Item = StoredItems.FindChecked(StackGuid);
    const FName ItemId = Item.ItemId;
    Item.CurStack -= Quantity;
    if (Item.CurStack == 0)
    {
        AssignedIndexes.Remove(Item.IndexPlacement);
        StoredItems.Remove(StackGuid);
    }
    if (!BlockInventoryUpdate)
    {
        InventoryUpdated();
        ItemRemoved(ItemId, Quantity);
    }
    return true;
}

void UInventoryComponent::RemoveItemQuantity(FName ItemId, int32 Quantity, int32& RemovedTotal)
{
    RemovedTotal = 0;
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || ItemId.IsNone() || Quantity <= 0 ||
        !HasConsistentSlots(*this, Grid.Total))
    {
        return;
    }
    for (auto It = StoredItems.CreateIterator(); It && RemovedTotal < Quantity; ++It)
    {
        FInventoryObjectData& Stack = It.Value();
        if (Stack.ItemId != ItemId || !FindOrdinaryItem(*this, Stack))
        {
            continue;
        }
        const int32 Removed = FMath::Min(Stack.CurStack, Quantity - RemovedTotal);
        Stack.CurStack -= Removed;
        RemovedTotal += Removed;
        if (Stack.CurStack == 0)
        {
            AssignedIndexes.Remove(Stack.IndexPlacement);
            It.RemoveCurrent();
        }
    }
    if (RemovedTotal > 0 && !BlockInventoryUpdate)
    {
        InventoryUpdated();
        ItemRemoved(ItemId, RemovedTotal);
    }
}

bool UInventoryComponent::UseStackItem(FGuid StackGuid)
{
    if (!PieEquipmentEnabled(*this) || !HasConsistentSlots(*this, GetPieGridSize(*this).Total)) return false;
    FInventoryObjectData* Stack = StoredItems.Find(StackGuid);
    if (!Stack || Stack->IndexPlacement >= 0) return false;
    const FItemData* Row = FindOrdinaryItem(*this, *Stack);
    if (!Row || !Row->CanPlaceQuickslot || !Row->UseOnHotkey || Row->InventoryMaxUses != 1 ||
        Stack->CurUsesLeft != 1 || Stack->CurStack > Row->InventoryMaxStack) return false;
    const FName Item = Stack->ItemId;
    if (--Stack->CurStack == 0)
    {
        AssignedIndexes.Remove(Stack->IndexPlacement);
        StoredItems.Remove(StackGuid);
    }
    if (!BlockInventoryUpdate)
    {
        ItemRemoved(Item, 1);
        InventoryUpdated();
        QuickSlotsUpdated();
    }
    return true;
}

int32 UInventoryComponent::UseItemType(FName SpecialTypeID, int32 UseQuantity)
{
    if (!IsStandalonePieInventory(*this))
    {
        return 0;
    }
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (SpecialTypeID.IsNone() || UseQuantity <= 0 || !HasConsistentSlots(*this, Grid.Total))
    {
        return UseQuantity;
    }

    int32 Remaining = UseQuantity;
    bool Changed = false;
    for (auto Entry = StoredItems.CreateIterator(); Entry && Remaining > 0; ++Entry)
    {
        FInventoryObjectData& Item = Entry.Value();
        const FItemData* Row = FindOrdinaryItem(*this, Item);
        if (!Row || Row->ItemSpecialType != SpecialTypeID)
        {
            continue;
        }
        // Items with explicit uses spend their charge count. The rest spend stack units.
        int32& Available = Row->InventoryMaxUses > 0 ? Item.CurUsesLeft : Item.CurStack;
        const int32 Spent = FMath::Clamp(Available, 0, Remaining);
        Available -= Spent;
        Remaining -= Spent;
        if (Available <= 0)
        {
            AssignedIndexes.Remove(Item.IndexPlacement);
            Entry.RemoveCurrent();
        }
        Changed = true;
    }
    if (Changed && !BlockInventoryUpdate)
    {
        InventoryUpdated();
    }
    return Remaining;
}

bool UInventoryComponent::CheckStackExists(FGuid StackGuid)
{
    if (!PieEquipmentEnabled(*this)) return false;
    const FInventoryObjectData* Item = StoredItems.Find(StackGuid);
    return Item && CheckStackQuantityExists(StackGuid, Item->CurStack);
}

bool UInventoryComponent::CheckStackQuantityExists(FGuid StackGuid, int32 Quantity)
{
    const FPieGridSize Grid = GetPieGridSize(*this);
    const FInventoryObjectData* Item = StoredItems.Find(StackGuid);
    if (Quantity <= 0 || !Item || Item->CurStack < Quantity ||
        !IsSlotInGrid(Item->IndexPlacement, Grid.Ordinary()) || !HasConsistentSlots(*this, Grid.Total))
    {
        return false;
    }
    if (Item->CurStack != Quantity)
    {
        const FOrdinaryMigration Migration = ReadOrdinaryMigration();
        if (Migration.Source != this || Migration.Drag->ObjectData.StackGuid != StackGuid ||
            Migration.Drag->ObjectData.CurStack != Quantity)
        {
            return false;
        }
    }
    const FItemData* Row = FindOrdinaryItem(*this, *Item);
    return Row && Quantity <= Row->InventoryMaxStack;
}

int32 UInventoryComponent::GetInventoryLenght()
{
    return GetPieGridSize(*this, true).Total;
}

int32 UInventoryComponent::GetQuickSlotNum()
{
    return PieQuickCount(*this);
}

TArray<FInventoryGridData> UInventoryComponent::GetQuickSlotList()
{
    TArray<FInventoryGridData> Cells;
    const int32 Count = PieQuickCount(*this);
    for (int32 Number = 1; Number <= Count; ++Number) Cells.Add(QuickCell(*this, -Number));
    return Cells;
}

TArray<FQuestSlotListItem> UInventoryComponent::GetQuestItemList()
{
    TArray<FQuestSlotListItem> Result;
    if (IsPlayerInventory && PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        for (const TPair<FName, int32>& Entry : QuestItems)
        {
            if (!Entry.Key.IsNone() && Entry.Value > 0)
            {
                FQuestSlotListItem& Item = Result.AddDefaulted_GetRef();
                Item.ItemId = Entry.Key;
                Item.Quantity = Entry.Value;
            }
        }
    }
    return Result;
}

FName UInventoryComponent::GetQuickSlotItem(int32 Index)
{
    return GetQuickSlotItemData(Index).ItemId;
}

FInventoryObjectData UInventoryComponent::GetQuickSlotItemData(int32 Index)
{
    if (Index < 0 || Index >= PieQuickCount(*this)) return {};
    return QuickCell(*this, -1 - Index).ObjectData;
}

void UInventoryComponent::AddQuestItem(FName ItemId, int32 Quantity)
{
    if (!IsPlayerInventory || !PieOrdinaryCraft::IsEnabled(GetOwner()) || Quantity <= 0 ||
        ItemId.IsNone() || !ItemDatabase || !ItemDatabase->FindRow<FItemData>(ItemId, TEXT("PIE quest item"), false))
    {
        return;
    }
    const int32 Before = QuestItems.FindRef(ItemId);
    if (Before >= 0 && Quantity <= MAX_int32 - Before)
    {
        QuestItems.Add(ItemId, Before + Quantity);
        QuestItemsUpdated();
    }
}

bool UInventoryComponent::HasQuestItem(FName ItemId, int32 Quantity)
{
    return IsPlayerInventory && PieOrdinaryCraft::IsEnabled(GetOwner()) &&
        !ItemId.IsNone() && Quantity > 0 && QuestItems.FindRef(ItemId) >= Quantity;
}

void UInventoryComponent::RemoveQuestItem(FName ItemId, int32 Quantity)
{
    if (!HasQuestItem(ItemId, Quantity))
    {
        return;
    }
    int32& Stored = QuestItems.FindChecked(ItemId);
    Stored -= Quantity;
    if (Stored == 0)
    {
        QuestItems.Remove(ItemId);
    }
    QuestItemsUpdated();
}

void UInventoryComponent::RemoveAllQuestItems(FName ItemId)
{
    if (IsPlayerInventory && PieOrdinaryCraft::IsEnabled(GetOwner()) && !ItemId.IsNone() &&
        QuestItems.Remove(ItemId) > 0)
    {
        QuestItemsUpdated();
    }
}

void UInventoryComponent::PurgeQuestItems()
{
    if (IsPlayerInventory && PieOrdinaryCraft::IsEnabled(GetOwner()) && !QuestItems.IsEmpty())
    {
        QuestItems.Reset();
        QuestItemsUpdated();
    }
}

void UInventoryComponent::SetCustomSizeBoost(int32 SizeBoost)
{
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || IsPlayerInventory || Grid.Concealed != 0 ||
        !HasConsistentSlots(*this, Grid.Total))
    {
        return;
    }
    const int32 NewBoost = FMath::Clamp(SizeBoost, 0, 250);
    const int64 NewCount = static_cast<int64>(Grid.Total) - CustomSizeBoost + NewBoost;
    if (NewCount <= 0 || NewCount > MAX_int32)
    {
        return;
    }
    // Keep occupied cells until the caller can clear them. World-drop overflow
    // belongs to the cooked resize path and needs its own gameplay validation.
    for (const auto& Slot : AssignedIndexes)
    {
        if (Slot.Key >= NewCount)
        {
            return;
        }
    }
    if (CustomSizeBoost != NewBoost)
    {
        CustomSizeBoost = NewBoost;
        if (!BlockInventoryUpdate)
        {
            InventoryUpdated();
        }
    }
}

void UInventoryComponent::SetBlockInventoryUpdate(bool BlockState)
{
    if (IsStandalonePieInventory(*this))
    {
        BlockInventoryUpdate = BlockState;
    }
}

int32 UInventoryComponent::GetInventoryFreeSpace()
{
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !HasConsistentSlots(*this, Grid.Total))
    {
        return 0;
    }
    int32 Empty = Grid.Ordinary();
    for (const auto& Slot : AssignedIndexes)
    {
        Empty -= IsSlotInGrid(Slot.Key, Grid.Ordinary()) ? 1 : 0;
    }
    return Empty;
}

int32 UInventoryComponent::GetInventoryItemSpace(FName ItemId)
{
    if (IsPlayerInventory || !PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return 0;
    }

    FInventoryObjectData Probe;
    const FItemData* Row = NewStockPayload(*this, ItemId, FString(), Probe);
    if (!Row)
    {
        return 0;
    }

    const int64 FreeSpace = static_cast<int64>(GetInventoryFreeSpace()) * Row->InventoryMaxStack;
    return static_cast<int32>(FMath::Min<int64>(FreeSpace + GetInventoryStackSpace(ItemId), MAX_int32));
}

int32 UInventoryComponent::GetInventoryStackSpace(FName ItemId)
{
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (IsPlayerInventory || !PieOrdinaryCraft::IsEnabled(GetOwner()) || !HasConsistentSlots(*this, Grid.Total))
    {
        return 0;
    }
    FInventoryObjectData Probe;
    // This query has no timeout argument, so it measures room for an untimed add.
    const FItemData* Row = NewStockPayload(*this, ItemId, FString(), Probe);
    if (!Row)
    {
        return 0;
    }
    int64 Space = 0;
    for (const auto& Entry : StoredItems)
    {
        const FInventoryObjectData& Stack = Entry.Value;
        if (IsSlotInGrid(Stack.IndexPlacement, Grid.Ordinary()) && IsSameStackPayload(Stack, Probe))
        {
            Space += FMath::Max(0, Row->InventoryMaxStack - Stack.CurStack);
        }
    }
    return static_cast<int32>(FMath::Min<int64>(Space, MAX_int32));
}

int32 UInventoryComponent::GetInventoryStackSpaceDynamic(FInventoryObjectData ObjectData)
{
    return FindSinglePiePackageSlot(*this, ObjectData) == INDEX_NONE ? 0 : 1;
}

int32 UInventoryComponent::GetInventoryConceladSlotCount()
{
    return GetPieGridSize(*this).Concealed;
}

void UInventoryComponent::GetInventoryGrid(TArray<FInventoryGridData>& OutGridData)
{
    OutGridData.Reset();
    const FPieGridSize Grid = GetPieGridSize(*this, true);
    if (!HasConsistentSlots(*this, Grid.Total))
    {
        return;
    }
    OutGridData.SetNum(Grid.Total);
    const int32 Damaged = FMath::Clamp(GetInventoryDamagedSlotCount(), 0, Grid.Ordinary());
    for (int32 Index = 0; Index < Grid.Total; ++Index)
    {
        FInventoryGridData& Cell = OutGridData[Index];
        Cell.ObjectData.IndexPlacement = Index;
        Cell.Concealed = Index >= Grid.Ordinary();
        Cell.Damaged = Index >= Grid.Ordinary() - Damaged && !Cell.Concealed;
        if (const FGuid* Guid = AssignedIndexes.Find(Index))
        {
            Cell.ObjectData = StoredItems.FindChecked(*Guid);
            Cell.Occupied = true;
        }
    }
}

int32 UInventoryComponent::GetInventoryDamagedSlotCount()
{
    if (!PieEquipmentEnabled(*this) || !ItemDatabase)
    {
        return 0;
    }

    int64 Damaged = 0;
    for (const auto& Entry : WornClothes)
    {
        if (Entry.Value.CurHealth != 0.0f)
        {
            continue;
        }
        const FItemData* Row = FindOrdinaryItem(*this, Entry.Value);
        const float Slots = Row ? Row->ItemProperties.FindRef(TEXT("SLOT-OLD")) : 0.0f;
        if (FMath::IsFinite(Slots) && Slots > 0.0f && Slots <= 1000000.0f)
        {
            Damaged += FMath::RoundToInt(Slots);
        }
    }
    return static_cast<int32>(FMath::Min<int64>(Damaged, MAX_int32));
}

bool UInventoryComponent::CompareItemsStackable(FInventoryObjectData Object1, FInventoryObjectData Object2)
{
    return GetPieGridSize(*this).Ordinary() > 0 && FindOrdinaryItem(*this, Object1) &&
        FindOrdinaryItem(*this, Object2) && IsSameStackPayload(Object1, Object2);
}

void UInventoryComponent::PurgeInventory()
{
    if (!IsStandalonePieInventory(*this) || (StoredItems.IsEmpty() && AssignedIndexes.IsEmpty()))
    {
        return;
    }

    StoredItems.Reset();
    AssignedIndexes.Reset();
    // The cooked path refreshes the grid even while individual updates are blocked.
    InventoryUpdated();
}

FInventoryObjectData UInventoryComponent::ConstructInventoryDefaults(FName SourceItemID)
{
    FInventoryObjectData Stack;
    if (!IsStandalonePieInventory(*this) || !NewStockPayload(*this, SourceItemID, FString(), Stack))
    {
        return FInventoryObjectData();
    }

    Stack.StackGuid = FGuid::NewGuid();
    Stack.IndexPlacement = INDEX_NONE;
    Stack.CurStack = 1;
    return Stack;
}

FInventoryGridData UInventoryComponent::GetSpecialSlotContent(FName SlotID)
{
    FInventoryGridData Slot;
    if (IsStandalonePieInventory(*this))
    {
        if (const FInventoryObjectData* Item = SpecialItems.Find(SlotID))
        {
            Slot.Occupied = true;
            Slot.ObjectData = *Item;
        }
    }
    return Slot;
}

bool UInventoryComponent::TrySetSpecialSlotContent(FName SlotID, FInventoryObjectData content)
{
    if (!IsStandalonePieInventory(*this) || SlotID.IsNone() || !FindOrdinaryItem(*this, content) ||
        content.CurStack != 1 || SpecialItems.Contains(SlotID))
    {
        return false;
    }

    SpecialItems.Add(SlotID, MoveTemp(content));
    SpecialSlotsUpdated();
    return true;
}

void UInventoryComponent::GetSpecialSlotsList(TArray<FSpecialSlotListItem>& OutSlots)
{
    OutSlots.Reset();
    if (!IsStandalonePieInventory(*this))
    {
        return;
    }

    OutSlots.Reserve(SpecialSlots.Num());
    for (FName SlotID : SpecialSlots)
    {
        FSpecialSlotListItem& Entry = OutSlots.AddDefaulted_GetRef();
        Entry.SlotID = SlotID;
        Entry.SlotData = GetSpecialSlotContent(SlotID);
    }
}

void UInventoryComponent::RemoveSpecialSlotItem(FName SlotID)
{
    if (IsStandalonePieInventory(*this) && SpecialItems.Remove(SlotID) > 0)
    {
        SpecialSlotsUpdated();
    }
}

void UInventoryComponent::SpecialSlotDamage(FName SlotID, float Damage, bool DestroyOnZero)
{
    FInventoryObjectData* Item = IsStandalonePieInventory(*this) ? SpecialItems.Find(SlotID) : nullptr;
    if (!ApplyPieDamage(Item, Damage))
    {
        return;
    }
    if (DestroyOnZero && Item->CurHealth == 0.0f)
    {
        SpecialItems.Remove(SlotID);
    }
    SpecialSlotsUpdated();
}

void UInventoryComponent::QuickSlotDamage(int32 Index, float Damage, bool DestroyOnZero)
{
    if (Index < 0 || Index >= PieQuickCount(*this) || !HasConsistentSlots(*this, GetPieGridSize(*this).Total))
    {
        return;
    }
    const int32 Placement = -1 - Index;
    const FGuid* Guid = AssignedIndexes.Find(Placement);
    FInventoryObjectData* Item = Guid ? StoredItems.Find(*Guid) : nullptr;
    if (!ApplyPieDamage(Item, Damage))
    {
        return;
    }
    if (DestroyOnZero && Item->CurHealth == 0.0f)
    {
        StoredItems.Remove(*Guid);
        AssignedIndexes.Remove(Placement);
    }
    if (!BlockInventoryUpdate)
    {
        InventoryUpdated();
    }
}

FInventoryGridData UInventoryComponent::GetClothesSlotContent(FName SlotID)
{
    FInventoryGridData Cell;
    if (PieEquipmentEnabled(*this))
    {
        if (const FInventoryObjectData* Item = WornClothes.Find(SlotID))
        {
            Cell.ObjectData = *Item;
            Cell.Occupied = true;
        }
    }
    return Cell;
}

bool UInventoryComponent::TrySetClothesSlotContent(FName SlotID, FInventoryObjectData content)
{
    if (!PieEquipmentEnabled(*this) || !UsesClothes || !ClothesSlotDT ||
        SlotID.IsNone() || !ClothesSlotDT->GetRowMap().Contains(SlotID) || content.CurStack != 1)
    {
        return false;
    }
    const auto* Row = FindOrdinaryItem(*this, content);
    const FPieGridSize Before = GetPieGridSize(*this);
    if (!Row || Row->ItemCategory != EItemCategory::Clothes || Row->ItemSpecialType != SlotID ||
        !HasConsistentSlots(*this, Before.Total))
    {
        return false;
    }

    FClothesChange Change(*this);
    const auto* Worn = WornClothes.Find(SlotID);
    int32 ReturnIndex = INDEX_NONE;
    if (Worn)
    {
        // Exchange uses the grid cell freed by the incoming garment.
        const auto* Incoming = StoredItems.Find(content.StackGuid);
        if (!Incoming || Incoming->CurStack != 1 || !IsSlotInGrid(Incoming->IndexPlacement, Before.Ordinary()) ||
            !IsSameStackPayload(*Incoming, content))
        {
            return false;
        }
        ReturnIndex = Incoming->IndexPlacement;
        Change.Indexes.Remove(ReturnIndex);
        Change.Items.Remove(content.StackGuid);
    }
    if (!content.StackGuid.IsValid())
    {
        content.StackGuid = FGuid::NewGuid();
    }
    Change.Clothes.Add(SlotID, content);
    if (!Change.Fit(*this, Before, Worn, ReturnIndex))
    {
        return false;
    }
    Change.Commit(*this, !BlockInventoryUpdate);
    return true;
}

void UInventoryComponent::RemoveClothItem(FName SlotID)
{
    const FPieGridSize Before = GetPieGridSize(*this);
    if (!PieEquipmentEnabled(*this) || !WornClothes.Contains(SlotID) || !HasConsistentSlots(*this, Before.Total))
    {
        return;
    }
    FClothesChange Change(*this);
    Change.Clothes.Remove(SlotID);
    if (Change.Fit(*this, Before))
    {
        Change.Commit(*this, !BlockInventoryUpdate);
    }
}

void UInventoryComponent::GetWornAllClothes(TArray<FInventoryObjectData>& OutClothes)
{
    OutClothes.Reset();
    if (PieEquipmentEnabled(*this)) WornClothes.GenerateValueArray(OutClothes);
}

void UInventoryComponent::GetClothSlotsList(TArray<FSpecialSlotListItem>& OutSlots)
{
    OutSlots.Reset();
    if (!PieEquipmentEnabled(*this) || !UsesClothes || !ClothesSlotDT) return;
    for (const FName Slot : ClothesSlotDT->GetRowNames())
    {
        FSpecialSlotListItem& Entry = OutSlots.AddDefaulted_GetRef();
        Entry.SlotID = Slot;
        Entry.SlotData = GetClothesSlotContent(Slot);
    }
}

void UInventoryComponent::GetClothesStats(TArray<FPropertyListItem>& AllProperties)
{
    AllProperties.Reset();
    if (!PieEquipmentEnabled(*this) || !UsesClothes || !ItemDatabase)
    {
        return;
    }

    TMap<FName, float> Totals;
    for (const auto& Slot : WornClothes)
    {
        const FItemData* Row = ItemDatabase->FindRow<FItemData>(
            Slot.Value.ItemId, TEXT("Standalone PIE clothes stats"), false);
        if (!Row)
        {
            continue;
        }
        for (const auto& Property : Row->ItemProperties)
        {
            if (!Property.Key.IsNone() && FMath::IsFinite(Property.Value))
            {
                Totals.FindOrAdd(Property.Key) += Property.Value;
            }
        }
    }

    TArray<FName> PropertyIDs;
    Totals.GetKeys(PropertyIDs);
    PropertyIDs.Sort(FNameLexicalLess());
    for (const FName PropertyID : PropertyIDs)
    {
        FPropertyListItem& Property = AllProperties.AddDefaulted_GetRef();
        Property.PropertyID = PropertyID;
        Property.PropertyValue = Totals.FindChecked(PropertyID);
    }
}

void UInventoryComponent::SetDefaultClothes()
{
    if (!PieEquipmentEnabled(*this) || !UsesClothes || !ItemDatabase) return;
    bool Changed = false;
    {
        TGuardValue<bool> Guard(BlockInventoryUpdate, true);
        for (const auto& Pair : DefaultClothes)
        {
            const FItemData* Row = ItemDatabase->FindRow<FItemData>(Pair.Value, TEXT("PIE default clothes"), false);
            if (!Row || WornClothes.Contains(Pair.Key)) continue;
            FInventoryObjectData Item;
            Item.ItemId = Pair.Value;
            Item.CurStack = 1;
            Item.CurHealth = Row->InventoryMaxHealth * 0.3f;
            Changed |= TrySetClothesSlotContent(Pair.Key, Item);
        }
    }
    if (Changed && !BlockInventoryUpdate) { ClothesUpdated(); InventoryUpdated(); }
}

void UInventoryComponent::AddClothDamage(FName SlotID, float Damage)
{
    if (PieEquipmentEnabled(*this) && ApplyPieDamage(WornClothes.Find(SlotID), Damage) && !BlockInventoryUpdate)
    {
        ClothesUpdated();
        InventoryUpdated();
    }
}

void UInventoryComponent::GetInventoryWeight(float& WeightTotal, FInventoryWeightDetails& WeightDetails)
{
    WeightTotal = 0.0f;
    WeightDetails = FInventoryWeightDetails();
    const FPieGridSize Grid = GetPieGridSize(*this);
    if (!HasConsistentSlots(*this, Grid.Total))
    {
        return;
    }
    double TotalGrams = 0.0;
    for (const auto& Entry : StoredItems)
    {
        const FInventoryObjectData& Stack = Entry.Value;
        const FItemData* Row = FindOrdinaryItem(*this, Stack);
        if (!Row || !FMath::IsFinite(Row->InventoryWeightGrams) || Row->InventoryWeightGrams < 0.0f)
        {
            continue;
        }
        TotalGrams += static_cast<double>(Row->InventoryWeightGrams) * Stack.CurStack;
    }
    if (TotalGrams <= MAX_flt)
    {
        WeightTotal = static_cast<float>(TotalGrams);
        WeightDetails.WeightItems = WeightTotal;
    }
}

bool UInventoryComponent::HasInventorySpaceForTransaction(FName ItemId, int32 ItemCount, TArray<FGuid> SourceGuids, TArray<int32> SourceQuantities)
{
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !IsPlayerInventory || ItemCount <= 0 ||
        SourceGuids.Num() != 1 || SourceQuantities.Num() != 1 || SourceQuantities[0] <= 0)
    {
        return false;
    }

    const FInventoryObjectData* Package = StoredItems.Find(SourceGuids[0]);
    const FPieGridSize Grid = GetPieGridSize(*this);
    FInventoryObjectData Cash;
    const FItemData* Row = NewStockPayload(*this, ItemId, FString(), Cash);
    if (!Package || !IsPureUnitPiePackage(*Package) || SourceQuantities[0] > Package->CurStack ||
        !IsSlotInGrid(Package->IndexPlacement, Grid.Ordinary()) || !HasConsistentSlots(*this, Grid.Total) ||
        !Row || !IsPieUnitCash(*this, Row->ValueCurrency, Cash))
    {
        return false;
    }
    const int32 ReleasedSlot = SourceQuantities[0] == Package->CurStack ? Package->IndexPlacement : INDEX_NONE;
    return PieCashCapacity(*this, Grid, Cash, Row->InventoryMaxStack, ReleasedSlot) >= ItemCount;
}

bool UInventoryComponent::SwapStacksWith(UInventoryComponent* Other, FGuid MyStack, FGuid OtherStack) {
    if (!IsValid(Other))
    {
        return false;
    }
    const FInventoryObjectData* Mine = StoredItems.Find(MyStack);
    const FInventoryObjectData* Theirs = Other->StoredItems.Find(OtherStack);
    if (!Mine || !Theirs || !CanSwapStacks(Other, *Theirs, *Mine))
    {
        return false;
    }
    if (Other == this)
    {
        return SwitchStacks(MyStack, OtherStack);
    }

    FInventoryObjectData Incoming = *Theirs;
    FInventoryObjectData Outgoing = *Mine;
    Swap(Incoming.IndexPlacement, Outgoing.IndexPlacement);
    StoredItems.Remove(MyStack);
    Other->StoredItems.Remove(OtherStack);
    AssignedIndexes.FindChecked(Incoming.IndexPlacement) = OtherStack;
    Other->AssignedIndexes.FindChecked(Outgoing.IndexPlacement) = MyStack;
    StoredItems.Add(OtherStack, MoveTemp(Incoming));
    Other->StoredItems.Add(MyStack, MoveTemp(Outgoing));
    if (!BlockInventoryUpdate)
    {
        InventoryUpdated();
    }
    if (IsValid(Other) && !Other->BlockInventoryUpdate)
    {
        Other->InventoryUpdated();
    }
    return true;
}

bool UInventoryComponent::SwapStackWithClothesSlot(FName SlotID, UInventoryComponent* Source, FGuid SourceGuid)
{
    if (Source != this || !IsClothesSlot(SlotID))
    {
        return false;
    }
    const FPieGridSize Before = GetPieGridSize(*this);
    const FInventoryObjectData* Stack = StoredItems.Find(SourceGuid);
    if (!Stack || Stack->CurStack != 1 || !IsSlotInGrid(Stack->IndexPlacement, Before.Ordinary()) ||
        !ClothFitsSlot(Stack->ItemId, SlotID) || !FitsOrdinaryStack(*this, *Stack) ||
        !HasConsistentSlots(*this, Before.Total))
    {
        return false;
    }
    if (WornClothes.Contains(SlotID))
    {
        return TrySetClothesSlotContent(SlotID, *Stack);
    }

    FClothesChange Change(*this);
    Change.Indexes.Remove(Stack->IndexPlacement);
    Change.Items.Remove(SourceGuid);
    Change.Clothes.Add(SlotID, *Stack);
    if (!Change.Fit(*this, Before))
    {
        return false;
    }
    Change.Commit(*this, !BlockInventoryUpdate);
    return true;
}

bool UInventoryComponent::SwapCollectionCloth(FName SlotID, UCartelManagerComponent& Cartel, FGuid CollectionGuid)
{
    const FInventoryObjectData* Incoming = Cartel.ClothesCollectionCartel.Find(CollectionGuid);
    const FString* PrivateOwner = Cartel.ClothesPrivateAssigns.Find(CollectionGuid);
    const FPieGridSize Before = GetPieGridSize(*this);
    if (Cartel.GetWorld() != GetWorld() || !Incoming || !CollectionGuid.IsValid() ||
        Incoming->StackGuid != CollectionGuid || Incoming->CurStack != 1 ||
        (PrivateOwner && !PrivateOwner->IsEmpty()) || !ClothFitsSlot(Incoming->ItemId, SlotID) ||
        !FitsOrdinaryStack(*this, *Incoming) || !HasConsistentSlots(*this, Before.Total) ||
        StoredItems.Contains(CollectionGuid))
    {
        return false;
    }
    const auto HasIncomingGuid = [CollectionGuid](const auto& Slot)
    {
        return Slot.Value.StackGuid == CollectionGuid;
    };
    if (Algo::AnyOf(WornClothes, HasIncomingGuid) || Algo::AnyOf(SpecialItems, HasIncomingGuid))
    {
        return false;
    }

    FClothesChange Change(*this);
    FInventoryObjectData Equipped = *Incoming;
    Equipped.IndexPlacement = INDEX_NONE;
    Change.Clothes.Add(SlotID, MoveTemp(Equipped));
    if (!Change.Fit(*this, Before))
    {
        return false;
    }

    const FInventoryObjectData* Worn = WornClothes.Find(SlotID);
    if (Worn && (Worn->CurStack != 1 || !ClothFitsSlot(Worn->ItemId, SlotID)))
    {
        return false;
    }
    Cartel.ClothesCollectionCartel.Remove(CollectionGuid);
    Cartel.ClothesPrivateAssigns.Remove(CollectionGuid);
    if (Worn)
    {
        FInventoryObjectData Returned = *Worn;
        Returned.StackGuid = FGuid::NewGuid();
        Returned.IndexPlacement = INDEX_NONE;
        Cartel.ClothesCollectionCartel.Add(Returned.StackGuid, MoveTemp(Returned));
    }
    Change.Commit(*this, !BlockInventoryUpdate);
    Cartel.ClothCollectionChanged();
    return true;
}

bool UInventoryComponent::SwapCollectionClothWithStack(UCartelManagerComponent& Cartel, FGuid CollectionGuid, FGuid StackGuid)
{
    const FPieGridSize Grid = GetPieGridSize(*this);
    const FInventoryObjectData* Incoming = Cartel.ClothesCollectionCartel.Find(CollectionGuid);
    FInventoryObjectData* Existing = StoredItems.Find(StackGuid);
    if (!PieEquipmentEnabled(*this) || Cartel.GetWorld() != GetWorld() || !CollectionGuid.IsValid() ||
        !Incoming || Incoming->StackGuid != CollectionGuid || Incoming->CurStack != 1 ||
        !Existing || Existing->CurStack != 1 || !IsSlotInGrid(Existing->IndexPlacement, Grid.Ordinary()) ||
        !HasConsistentSlots(*this, Grid.Total) || StoredItems.Contains(CollectionGuid) ||
        Cartel.ClothesCollectionCartel.Contains(StackGuid) ||
        !Cartel.ClothesPrivateAssigns.FindRef(CollectionGuid).IsEmpty())
    {
        return false;
    }
    const FItemData* IncomingRow = FindOrdinaryItem(*this, *Incoming);
    const FItemData* ExistingRow = FindOrdinaryItem(*this, *Existing);
    if (!IncomingRow || !ExistingRow || IncomingRow->ItemCategory != EItemCategory::Clothes ||
        ExistingRow->ItemCategory != EItemCategory::Clothes ||
        IncomingRow->ItemSpecialType != ExistingRow->ItemSpecialType)
    {
        return false;
    }
    const auto HasSwapGuid = [CollectionGuid, StackGuid](const auto& Slot)
    {
        return Slot.Value.StackGuid == CollectionGuid || Slot.Value.StackGuid == StackGuid;
    };
    if (Algo::AnyOf(WornClothes, HasSwapGuid) || Algo::AnyOf(SpecialItems, HasSwapGuid))
    {
        return false;
    }

    FInventoryObjectData Replacement = *Incoming;
    Replacement.StackGuid = StackGuid;
    Replacement.IndexPlacement = Existing->IndexPlacement;
    FInventoryObjectData Returned = *Existing;
    Returned.StackGuid = FGuid::NewGuid();

    Cartel.ClothesCollectionCartel.Remove(CollectionGuid);
    Cartel.ClothesPrivateAssigns.Remove(CollectionGuid);
    Cartel.ClothesCollectionCartel.Add(Returned.StackGuid, MoveTemp(Returned));
    *Existing = MoveTemp(Replacement);
    if (!BlockInventoryUpdate)
    {
        InventoryUpdated();
    }
    Cartel.ClothCollectionChanged();
    return true;
}

bool UInventoryComponent::ReplaceStack(FGuid StackGuid, FInventoryObjectData NewData) {
    const FPieGridSize Grid = GetPieGridSize(*this);
    FInventoryObjectData* Existing = StoredItems.Find(StackGuid);
    if (!Existing || !HasConsistentSlots(*this, Grid.Total) ||
        !IsSlotInGrid(Existing->IndexPlacement, Grid.Ordinary()) ||
        NewData.StackGuid != StackGuid || NewData.ItemId != Existing->ItemId ||
        NewData.CurStack != Existing->CurStack || !FitsOrdinaryStack(*this, NewData))
    {
        return false;
    }
    // The owning cell is part of the storage index, independent of the updated payload.
    NewData.IndexPlacement = Existing->IndexPlacement;
    *Existing = MoveTemp(NewData);
    if (!BlockInventoryUpdate)
    {
        InventoryUpdated();
    }
    return true;
}

bool UInventoryComponent::ReplaceSlotItem(FName SlotID, FInventoryObjectData NewItem, FInventoryObjectData& OutOld) {
    OutOld = FInventoryObjectData();
    FInventoryObjectData* Existing = SpecialItems.Find(SlotID);
    if (!Existing || IsClothesSlot(SlotID) || !NewItem.StackGuid.IsValid() || NewItem.CurStack != 1 ||
        !Existing->StackGuid.IsValid() || Existing->CurStack != 1 ||
        !ItemFitsSpecialSlot(NewItem.ItemId, SlotID) || !FitsOrdinaryStack(*this, NewItem) ||
        StoredItems.Contains(NewItem.StackGuid) || StoredItems.Contains(Existing->StackGuid))
    {
        return false;
    }
    for (const auto& Slot : SpecialItems)
    {
        if (Slot.Value.StackGuid == NewItem.StackGuid ||
            (Slot.Key != SlotID && Slot.Value.StackGuid == Existing->StackGuid))
        {
            return false;
        }
    }
    for (const auto& Slot : WornClothes)
    {
        if (Slot.Value.StackGuid == NewItem.StackGuid || Slot.Value.StackGuid == Existing->StackGuid)
        {
            return false;
        }
    }

    // The incoming item must already be detached. The caller receives the old item once.
    NewItem.IndexPlacement = INDEX_NONE;
    OutOld = *Existing;
    *Existing = MoveTemp(NewItem);
    if (!BlockInventoryUpdate)
    {
        SpecialSlotsUpdated();
    }
    return true;
}

bool UInventoryComponent::ItemFitsSpecialSlot(FName ItemId, FName SlotID) const {
    const FItemData* Item = FindPieItemRow(*this, ItemId);
    if (!Item || Item->ItemCategory == EItemCategory::Keys || SlotID.IsNone() ||
        !SpecialSlotsDT || SpecialSlotsDT->GetRowStruct() != FInventorySpecialSlotData::StaticStruct())
    {
        return false;
    }
    const FInventorySpecialSlotData* Slot = SpecialSlotsDT->FindRow<FInventorySpecialSlotData>(
        SlotID, TEXT("PIE special slot"), false);
    return Slot && !Slot->SpecialTypeFilter.IsNone() && Item->ItemSpecialType == Slot->SpecialTypeFilter;
}

bool UInventoryComponent::IsKeyItem(FName ItemId) const {
    const FItemData* Item = FindPieItemRow(*this, ItemId);
    return Item && Item->ItemCategory == EItemCategory::Keys;
}

bool UInventoryComponent::IsClothingPiece(FInventoryObjectData Item) const {
    const FItemData* Row = FindPieItemRow(*this, Item.ItemId);
    return Row && Row->ItemCategory == EItemCategory::Clothes;
}

bool UInventoryComponent::IsClothesSlot(FName SlotID) const {
    return PieEquipmentEnabled(*this) && UsesClothes && ClothesSlotDT && !SlotID.IsNone() &&
        ClothesSlotDT->GetRowMap().Contains(SlotID);
}

bool UInventoryComponent::ClothFitsSlot(FName ItemId, FName SlotID) const {
    const FItemData* Row = FindPieItemRow(*this, ItemId);
    return IsClothesSlot(SlotID) && Row && Row->ItemCategory == EItemCategory::Clothes &&
        Row->ItemSpecialType == SlotID;
}

bool UInventoryComponent::CanSwapStacks(const UInventoryComponent* From, FInventoryObjectData Dragged, FInventoryObjectData Target) const {
    if (!IsValid(From) || From->GetWorld() != GetWorld() || Dragged.StackGuid == Target.StackGuid)
    {
        return false;
    }
    const FPieGridSize SourceGrid = GetPieGridSize(*From);
    const FPieGridSize TargetGrid = GetPieGridSize(*this);
    if (!HasConsistentSlots(*From, SourceGrid.Total) || !HasConsistentSlots(*this, TargetGrid.Total))
    {
        return false;
    }
    const FInventoryObjectData* SourceStack = From->StoredItems.Find(Dragged.StackGuid);
    const FInventoryObjectData* TargetStack = StoredItems.Find(Target.StackGuid);
    if (!SourceStack || !TargetStack || !IsSlotInGrid(SourceStack->IndexPlacement, SourceGrid.Ordinary()) ||
        !IsSlotInGrid(TargetStack->IndexPlacement, TargetGrid.Ordinary()) ||
        SourceStack->IndexPlacement != Dragged.IndexPlacement || TargetStack->IndexPlacement != Target.IndexPlacement ||
        SourceStack->CurStack != Dragged.CurStack || TargetStack->CurStack != Target.CurStack ||
        !IsSameStackPayload(*SourceStack, Dragged) || !IsSameStackPayload(*TargetStack, Target))
    {
        return false;
    }
    return (From == this || (!StoredItems.Contains(Dragged.StackGuid) && !From->StoredItems.Contains(Target.StackGuid))) &&
        FitsOrdinaryStack(*this, *SourceStack) && FitsOrdinaryStack(*From, *TargetStack);
}

bool UInventoryComponent::CanStackOnto(FInventoryObjectData Dragged, FInventoryObjectData Target) {
    // The transfer path still checks the receiving row's maximum and the selected quantity.
    return PieTransfersEnabled() && Dragged.CurStack > 0 && Target.CurStack > 0 &&
        HasOrdinaryPayload(Dragged) && HasOrdinaryPayload(Target) &&
        Dragged.StackGuid != Target.StackGuid && IsSameStackPayload(Dragged, Target);
}

bool UInventoryComponent::AcceptsItem(FName ItemId) const {
    const FItemData* Item = FindPieItemRow(*this, ItemId);
    return Item && Item->InventoryMaxStack > 0 &&
        (ItemTypeRestriction.IsNone() || Item->ItemSpecialType == ItemTypeRestriction);
}
