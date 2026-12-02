#include "HideoutMaster.h"
#include "CartelManagerComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "CraftRecipeeData.h"
#include "CraftStationClassData.h"
#include "HideoutData.h"
#include "HideoutEquipmentData.h"
#include "PieOrdinaryCraft.h"
#include "SubstanceData.h"
#include "UObject/Stack.h"
#include "UObject/UnrealType.h"

namespace
{
const FName SubstanceStorage(TEXT("HIDEOUT-SUBSTANCE-STORAGE"));

bool CanStoreKnownMix(AHideoutMaster& Hideout, const FGuid& MixGuid, float Amount)
{
    if (!PieOrdinaryCraft::IsEnabled(&Hideout) || !MixGuid.IsValid() || !FMath::IsFinite(Amount) ||
        Amount < 0.0f || Amount > Hideout.GetTotalStorageFreeSpace())
    {
        return false;
    }
    const AGameModeBase* GameMode = Hideout.GetWorld()->GetAuthGameMode();
    UCartelManagerComponent* Cartel = GameMode ? GameMode->FindComponentByClass<UCartelManagerComponent>() : nullptr;
    return Cartel && Cartel->GetMixStatus(MixGuid) != EMixStatus::DoesNotExist;
}

TArray<FPropertyListItem> MakePropertyList(const TMap<FName, float>& Properties)
{
    TArray<FPropertyListItem> Result;
    Result.Reserve(Properties.Num());
    for (const auto& Property : Properties)
    {
        FPropertyListItem& Item = Result.AddDefaulted_GetRef();
        Item.PropertyID = Property.Key;
        Item.PropertyValue = Property.Value;
    }
    return Result;
}

template <typename RowType>
const RowType* FindCraftRow(const UDataTable* Table, FName Id)
{
    return Table && Table->GetRowStruct() == RowType::StaticStruct()
        ? Table->FindRow<RowType>(Id, TEXT("Standalone PIE ordinary craft"), false)
        : nullptr;
}

const FCraftRecipeeData* FindPieCraftRecipe(const AHideoutMaster& Hideout, FName RecipeId)
{
    const auto* Recipe = FindCraftRow<FCraftRecipeeData>(Hideout.CraftingRecipiesDatabase, RecipeId);
    if (!Recipe || Recipe->OutputItems.Num() != 1 ||
        !Recipe->OutputSubstances.IsEmpty() || !Recipe->OutputChanceItems.IsEmpty() ||
        !Recipe->RequiredFeatures.IsEmpty() || !Recipe->RequiredEquipment.IsEmpty() ||
        Recipe->WasteAmount != 0.0f || !FMath::IsFinite(Recipe->BaseCraftTime) || Recipe->BaseCraftTime <= 0.0f)
    {
        return nullptr;
    }
    const auto Output = Recipe->OutputItems.CreateConstIterator();
    if (Output.Key().IsNone() || Output.Value() <= 0)
    {
        return nullptr;
    }
    for (const auto& Input : Recipe->InputItems)
    {
        if (Input.Key.IsNone() || Input.Value <= 0)
        {
            return nullptr;
        }
    }
    for (const auto& Input : Recipe->InputSubstances)
    {
        if (Input.Key.IsNone() || !FMath::IsFinite(Input.Value) || Input.Value <= 0.0f ||
            !FindCraftRow<FSubstanceData>(Hideout.SubstanceDatabase, Input.Key))
        {
            return nullptr;
        }
    }
    return Recipe;
}

const FHideoutEquipmentData* FindDeployedEquipmentRow(const AHideoutMaster& Hideout, FGuid Station)
{
    const auto* Deployed = Hideout.DeployedEquipment.Find(Station);
    return Deployed
        ? FindCraftRow<FHideoutEquipmentData>(Hideout.EquipmentDatabase, Deployed->EquipmentID)
        : nullptr;
}

float GetLotDuration(const AHideoutMaster& Hideout, const FCraftRecipeeData& Recipe, FGuid Station, float Speed)
{
    if (const auto* Equipment = FindDeployedEquipmentRow(Hideout, Station))
    {
        if (const float* Multiplier = Hideout.CraftingStationSpeedMap.Find(Equipment->EquipmentCraftingStationID))
        {
            Speed *= *Multiplier;
        }
    }
    const float Duration = Speed > 0.0f ? Recipe.BaseCraftTime / Speed : Recipe.BaseCraftTime;
    return FMath::IsFinite(Duration) && Duration > 0.0f ? Duration : Recipe.BaseCraftTime;
}
}

AHideoutMaster::AHideoutMaster(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->HideoutDatabase = NULL;
    this->EquipmentDatabase = NULL;
    this->CraftingStationDatabase = NULL;
    this->SubstanceDatabase = NULL;
    this->CraftingRecipiesDatabase = NULL;
    this->CheatCraftSpeedMultiplier = 1.00f;
    this->CraftingTickEnabled = false;
    this->CraftFillDuplicated = true;
    if (PieOrdinaryCraft::IsRequested())
    {
        PrimaryActorTick.bCanEverTick = true;
    }
}

void AHideoutMaster::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (CraftingTickEnabled)
    {
        CraftingTick(DeltaSeconds, false);
    }
}

void AHideoutMaster::UpdateEquipmentProperties() {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }
    CurEquipmentProperties.Reset();
    for (const auto& Entry : DeployedEquipment)
    {
        const auto* Row = FindCraftRow<FHideoutEquipmentData>(EquipmentDatabase, Entry.Value.EquipmentID);
        if (Row)
        {
            for (const auto& Property : Row->EquipmentProperties)
            {
                CurEquipmentProperties.FindOrAdd(Property.Key) += Property.Value;
            }
        }
    }
    HideoutPropertiesChanged();
}

bool AHideoutMaster::UpdateDeployedEquipmentTransform(FHideoutDeployedEqData EqData, FGuid EqGuid) {
    FHideoutDeployedEqData* Existing = PieOrdinaryCraft::IsEnabled(this) && EqGuid.IsValid()
        ? DeployedEquipment.Find(EqGuid) : nullptr;
    if (!Existing || Existing->EquipmentID != EqData.EquipmentID || !EqData.RelativeTransform.IsValid())
    {
        return false;
    }
    Existing->RelativeTransform = EqData.RelativeTransform;
    return true;
}

void AHideoutMaster::UpdateCraftingFlow(float TimeElapsed) {
    if (!PieOrdinaryCraft::IsEnabled(this) || bPieCraftTickInProgress ||
        !FMath::IsFinite(TimeElapsed) || TimeElapsed < 0.0f || TimeElapsed > MAX_int32)
    {
        return;
    }

    // Catch-up uses half-second batches and stops once no queue is left.
    const int64 Steps = FMath::CeilToInt64(static_cast<double>(TimeElapsed) * 2.0);
    for (int64 Step = 0; Step < Steps && (!CraftingQuery.IsEmpty() || !MixingQuery.IsEmpty()); ++Step)
    {
        if (!TickPieCrafting(0.5f, true))
        {
            break;
        }
    }
    CraftingQueryChanged();
}



void AHideoutMaster::SetCraftingTickEnabled(bool TickEnabled, float TimeElapsed) {
    if (PieOrdinaryCraft::IsEnabled(this))
    {
        if (TickEnabled && TimeElapsed > 0.0f)
        {
            UpdateCraftingFlow(TimeElapsed);
        }
        CraftingTickEnabled = TickEnabled;
        SetActorTickEnabled(TickEnabled);
    }
}

void AHideoutMaster::SetCheatCraftMultiplier(float NewMultiplier) {
    if (PieOrdinaryCraft::IsEnabled(this) && FMath::IsFinite(NewMultiplier) && NewMultiplier > 0.0f)
    {
        CheatCraftSpeedMultiplier = NewMultiplier;
    }
}


void AHideoutMaster::RemoveSubstance(FName SubstanceID, float RemoveAmount, bool RemoveAll) {
    if (!PieOrdinaryCraft::IsEnabled(this) || (!RemoveAll && (!FMath::IsFinite(RemoveAmount) || RemoveAmount <= 0.0f)))
    {
        return;
    }
    FStoredSubstanceData* Stock = StoredSubstances.Find(SubstanceID);
    if (!Stock)
    {
        return;
    }
    if (RemoveAll || RemoveAmount >= Stock->StoredAmount)
    {
        StoredSubstances.Remove(SubstanceID);
    }
    else
    {
        Stock->StoredAmount -= RemoveAmount;
    }
    SubstanceStorageChanged();
}

void AHideoutMaster::RemoveMix(FGuid MixGuid, float RemoveAmount, bool RemoveAll) {
    if (!PieOrdinaryCraft::IsEnabled(this) || !MixGuid.IsValid() ||
        (!RemoveAll && (!FMath::IsFinite(RemoveAmount) || RemoveAmount <= 0.0f)))
    {
        return;
    }
    FStoredSubstanceData* Stock = StoredMixes.Find(MixGuid);
    if (!Stock)
    {
        return;
    }
    if (RemoveAll || RemoveAmount >= Stock->StoredAmount)
    {
        StoredMixes.Remove(MixGuid);
    }
    else
    {
        Stock->StoredAmount -= RemoveAmount;
    }
    SubstanceStorageChanged();
}

void AHideoutMaster::RemoveDeployedEquipment(FGuid EqGuid) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }
    const FHideoutDeployedEqData* Equipment = DeployedEquipment.Find(EqGuid);
    if (!Equipment)
    {
        return;
    }
    for (const auto& Entry : CraftingQuery)
    {
        if (Entry.Value.CraftingStationGuid == EqGuid)
        {
            return;
        }
    }
    const FName Id = Equipment->EquipmentID;
    DeployedEquipment.Remove(EqGuid);
    if (int32* Count = DeployedEqQuantities.Find(Id))
    {
        if (*Count <= 1)
        {
            DeployedEqQuantities.Remove(Id);
        }
        else
        {
            --*Count;
        }
    }
    UpdateEquipmentProperties();
}

void AHideoutMaster::PurgeAllSubstanceStorage() {
    if (PieOrdinaryCraft::IsEnabled(this) && (!StoredSubstances.IsEmpty() || !StoredMixes.IsEmpty()))
    {
        StoredSubstances.Reset();
        StoredMixes.Reset();
        SubstanceStorageChanged();
    }
}


void AHideoutMaster::OutputCraftingQueryItem(FGuid ItemGuid, bool Simulation, float SpeedOverride, float CartelSpeedMultiplier) {
    if (!PieOrdinaryCraft::IsEnabled(this) || PieOutputAttempt != ItemGuid || !ItemGuid.IsValid())
    {
        return;
    }
    FCraftingQueryItem* Item = CraftingQuery.Find(ItemGuid);
    const auto* Recipe = Item ? FindPieCraftRecipe(*this, Item->CraftID) : nullptr;
    if (!Recipe || Item->CraftingQuantity <= 0)
    {
        return;
    }
    PieOutputAttempt.Invalidate();
    if (--Item->CraftingQuantity == 0)
    {
        CraftingQuery.Remove(ItemGuid);
        CraftingQueryPriority.Remove(ItemGuid);
    }
    else
    {
        Item->CraftingTimer = GetLotDuration(*this, *Recipe, Item->CraftingStationGuid, SpeedOverride * CartelSpeedMultiplier);
    }
    CraftingQueryChanged();
}




void AHideoutMaster::LoopCraftingQuery(FGuid ItemGuid) {
    if (PieOrdinaryCraft::IsEnabled(this) && ItemGuid.IsValid() && PieOutputAttempt == ItemGuid)
    {
        if (FCraftingQueryItem* Item = CraftingQuery.Find(ItemGuid))
        {
            Item->CraftingTimer = 2.0f;
            PieOutputAttempt.Invalidate();
            CraftingQueryChanged();
        }
    }
}


float AHideoutMaster::GetTotalWasteAmount() {
    const FStoredSubstanceData* Waste = PieOrdinaryCraft::IsEnabled(this) ? StoredSubstances.Find(TEXT("WASTE")) : nullptr;
    return Waste ? Waste->StoredAmount : 0.0f;
}

float AHideoutMaster::GetTotalStorageMass() {
    float Used = 0.0f;
    if (PieOrdinaryCraft::IsEnabled(this))
    {
        for (const auto& Entry : StoredSubstances)
        {
            Used += Entry.Value.StoredAmount;
        }
        for (const auto& Entry : StoredMixes)
        {
            Used += Entry.Value.StoredAmount;
        }
    }
    return Used;
}

float AHideoutMaster::GetTotalStorageFreeSpace() {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return 0.0f;
    }
    const float Free = GetMaxGeneralStorage() - GetTotalStorageMass();
    return FMath::IsFinite(Free) ? Free : -1.0f;
}

void AHideoutMaster::GetSubstanceStorageSize(FName SubstanceID, bool DedicatedOnly, float& TotalStored, float& MaxStorage) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }
    const FStoredSubstanceData* Stock = StoredSubstances.Find(SubstanceID);
    TotalStored = Stock ? Stock->StoredAmount : 0.0f;
    MaxStorage = Stock ? Stock->StoredMaxAdd : 0.0f;
    if (!DedicatedOnly || !Stock)
    {
        MaxStorage += GetMaxGeneralStorage();
    }
}

void AHideoutMaster::GetSubstanceList(TArray<FStoredSubstanceData>& SubstanceList) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }
    SubstanceList.Reset(StoredMixes.Num() + StoredSubstances.Num());
    for (const auto& Entry : StoredMixes)
    {
        SubstanceList.Add(Entry.Value);
    }
    for (const auto& Entry : StoredSubstances)
    {
        FStoredSubstanceData& Record = SubstanceList.Add_GetRef(Entry.Value);
        if (Record.SubstanceID.IsNone())
        {
            Record.SubstanceID = Entry.Key;
        }
    }
}

void AHideoutMaster::GetMixStorageSize(FGuid MixGuid, bool DedicatedOnly, float& TotalStored, float& MaxStorage) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }

    const FStoredSubstanceData* Stock = StoredMixes.Find(MixGuid);
    TotalStored = Stock ? Stock->StoredAmount : 0.0f;
    MaxStorage = Stock ? Stock->StoredMaxAdd : 0.0f;
    if (!DedicatedOnly || !Stock)
    {
        MaxStorage += GetMaxGeneralStorage();
    }
}

TArray<FMixingQueryItem> AHideoutMaster::GetMixingQuery(FGuid EquipmentGuid, bool SkipFiltering) {
    TArray<FMixingQueryItem> Result;
    if (PieOrdinaryCraft::IsEnabled(this))
    {
        for (const auto& Entry : MixingQuery)
        {
            if (SkipFiltering || Entry.Value.CraftingStationGuid == EquipmentGuid)
            {
                Result.Add(Entry.Value);
            }
        }
    }
    return Result;
}

float AHideoutMaster::GetMaxGeneralStorage() {
    return GetHideoutPropertyValue(SubstanceStorage);
}

TArray<FPropertyListItem> AHideoutMaster::GetHideoutTotalProperties() {
    const auto* Row = PieOrdinaryCraft::IsEnabled(this)
        ? FindCraftRow<FHideoutData>(HideoutDatabase, HideoutID) : nullptr;
    if (!Row)
    {
        return {};
    }
    TMap<FName, float> Total = Row->HideoutProperties;
    for (const auto& Entry : CurEquipmentProperties)
    {
        Total.FindOrAdd(Entry.Key) += Entry.Value;
    }
    return MakePropertyList(Total);
}

float AHideoutMaster::GetHideoutPropertyValue(FName PropertyID) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return 0.0f;
    }
    const auto* Row = FindCraftRow<FHideoutData>(HideoutDatabase, HideoutID);
    const float Base = Row ? Row->HideoutProperties.FindRef(PropertyID) : 0.0f;
    return Base + CurEquipmentProperties.FindRef(PropertyID);
}

TArray<FPropertyListItem> AHideoutMaster::GetHideoutDefaultProperties() {
    const auto* Row = PieOrdinaryCraft::IsEnabled(this)
        ? FindCraftRow<FHideoutData>(HideoutDatabase, HideoutID) : nullptr;
    return Row ? MakePropertyList(Row->HideoutProperties) : TArray<FPropertyListItem>();
}

TArray<FStoredSubstanceData> AHideoutMaster::GetDrugStock() {
    TArray<FStoredSubstanceData> Result;
    if (PieOrdinaryCraft::IsEnabled(this))
    {
        for (const auto& Entry : StoredSubstances)
        {
            const auto* Row = FindCraftRow<FSubstanceData>(SubstanceDatabase, Entry.Value.SubstanceID);
            if (Row && !Row->SubstanceDrugID.IsNone())
            {
                Result.Add(Entry.Value);
            }
        }
        for (const auto& Entry : StoredMixes)
        {
            Result.Add(Entry.Value);
        }
    }
    return Result;
}

TArray<FPropertyListItem> AHideoutMaster::GetDeployedEquipmentProperties() {
    return PieOrdinaryCraft::IsEnabled(this) ? MakePropertyList(CurEquipmentProperties) : TArray<FPropertyListItem>();
}

int32 AHideoutMaster::GetDeployedEqCount(const FName& EquipmentID) {
    return PieOrdinaryCraft::IsEnabled(this) ? DeployedEqQuantities.FindRef(EquipmentID) : 0;
}

void AHideoutMaster::GetCraftingQuery(FGuid EquipmentGuid, bool SkipFiltering, TArray<FCraftingQueryItem>& OutQuery) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }
    OutQuery.Reset();
    for (const FGuid& Id : CraftingQueryPriority)
    {
        if (const FCraftingQueryItem* Item = CraftingQuery.Find(Id))
        {
            if (SkipFiltering || Item->CraftingStationGuid == EquipmentGuid)
            {
                OutQuery.Add(*Item);
            }
        }
    }
}

FGuid AHideoutMaster::GetCraftDuplicate(FName RecipieID, FGuid StationGuid) {
    if (PieOrdinaryCraft::IsEnabled(this))
    {
        for (const FGuid& Id : CraftingQueryPriority)
        {
            if (const FCraftingQueryItem* Item = CraftingQuery.Find(Id))
            {
                if (Item->CraftID == RecipieID && Item->CraftingStationGuid == StationGuid)
                {
                    return Id;
                }
            }
        }
    }
    return FGuid{};
}

float AHideoutMaster::GetCategoryMaxStorage(FGuid CategoryGuid) {
    return GetMaxGeneralStorage();
}

void AHideoutMaster::GatherCraftingSationMaps() {
    if (!PieOrdinaryCraft::IsEnabled(this) || !CraftingStationDatabase ||
        CraftingStationDatabase->GetRowStruct() != FCraftStationClassData::StaticStruct())
    {
        return;
    }
    CraftingStationDatabase->ForeachRow<FCraftStationClassData>(TEXT("PIE craft station speed"),
        [this](const FName& RowName, const FCraftStationClassData& Row)
        {
            CraftingStationSpeedMap.Add(RowName, Row.WorkSpeedMultiplier);
        });
}

void AHideoutMaster::CraftingTick(float deltaTime, bool Simulation) {
    TickPieCrafting(deltaTime, Simulation);
}

bool AHideoutMaster::TickPieCrafting(float DeltaTime, bool Simulation)
{
    if (!PieOrdinaryCraft::IsEnabled(this) || bPieCraftTickInProgress ||
        !FMath::IsFinite(DeltaTime) || DeltaTime <= 0.0f)
    {
        return false;
    }
    const float Step = DeltaTime * CheatCraftSpeedMultiplier;
    if (!FMath::IsFinite(Step) || Step <= 0.0f)
    {
        return false;
    }
    const TArray<FGuid> Priority = CraftingQueryPriority;
    TSet<FGuid> VisitedStations;
    TGuardValue<bool> Guard(bPieCraftTickInProgress, true);
    bool bProgressed = false;
    // Output and queue notifications can synchronously modify the map.
    for (const FGuid& Id : Priority)
    {
        FCraftingQueryItem* Item = CraftingQuery.Find(Id);
        if (!Item || !Id.IsValid() || Item->CraftGuid != Id || Item->CraftingQuantity <= 0 ||
            !Item->CraftingStationGuid.IsValid() || VisitedStations.Contains(Item->CraftingStationGuid))
        {
            continue;
        }
        const FGuid Station = Item->CraftingStationGuid;
        VisitedStations.Add(Station);
        const FName Recipe = Item->CraftID;
        if (!DeployedEquipment.Contains(Station) || !FindPieCraftRecipe(*this, Recipe))
        {
            continue;
        }
        const float PreviousTimer = Item->CraftingTimer;
        const int32 PreviousQuantity = Item->CraftingQuantity;
        Item->CraftingTimer = FMath::Max(0.0f, PreviousTimer - Step);
        if (Item->CraftingTimer == 0.0f)
        {
            Item->CraftingTimer = 1.0f;
            TGuardValue<FGuid> Attempt(PieOutputAttempt, Id);
            TryOutputCraft(Recipe, Id, Station, Simulation);
            Item = CraftingQuery.Find(Id);
            if (Item && Item->CraftingQuantity == PreviousQuantity)
            {
                Item->CraftingTimer = 1.0f;
            }
        }
        bProgressed |= !Item || Item->CraftingTimer < PreviousTimer || Item->CraftingQuantity != PreviousQuantity;
    }
    return TickPieMixing(Step) || bProgressed;
}

bool AHideoutMaster::TickPieMixing(float Step)
{
    bool bProgressed = false;
    TArray<FGuid> QueryKeys;
    MixingQuery.GetKeys(QueryKeys);
    for (const FGuid& Key : QueryKeys)
    {
        FMixingQueryItem* Query = MixingQuery.Find(Key);
        if (!Query || !DeployedEquipment.Contains(Query->CraftingStationGuid) || Query->TimerIntervals <= 0.0f ||
            Query->BatchSizes <= 0.0f || Query->MixingGrams <= 0.0f ||
            !FMath::IsFinite(Query->CraftingTimer) || !FMath::IsFinite(Query->MixingGrams))
        {
            continue;
        }
        const float NewTimer = FMath::Max(0.0f, Query->CraftingTimer - Step);
        const double TimedBatches = FMath::CeilToDouble(static_cast<double>(NewTimer) / Query->TimerIntervals);
        const double RemainingBatches = FMath::CeilToDouble(static_cast<double>(Query->MixingGrams) / Query->BatchSizes);
        if (TimedBatches >= RemainingBatches)
        {
            bProgressed |= NewTimer != Query->CraftingTimer;
            Query->CraftingTimer = NewTimer;
            continue;
        }

        const float Batch = FMath::Min(Query->MixingGrams, Query->BatchSizes);
        if (!CanStoreKnownMix(*this, Query->MixGuid, Batch))
        {
            continue;
        }
        const FGuid Mix = Query->MixGuid;
        const FGuid Station = Query->CraftingStationGuid;
        Query->CraftingTimer = NewTimer;
        Query->MixingGrams -= Batch;
        if (Query->MixingGrams <= 0.0f)
        {
            MixingQuery.Remove(Key);
        }
        OutputMixingBatch(Mix, Station, Batch);
        MixingQueryChanged();
        bProgressed = true;
    }
    return bProgressed;
}


int32 AHideoutMaster::CheckMaxCrafterQuerySpace(FGuid CrafterGuid, bool HasLabTech) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return 0;
    }
#if WITH_EDITOR
    // The cooked request checks queue space before removing any ingredients.
    // Its recipe parameter is available only for that synchronous call.
    const FFrame* Frame = FFrame::GetThreadLocalTopStackFrame();
    if (Frame && Frame->Object == this && Frame->Node &&
        Frame->Node->GetFName() == TEXT("RequestStartCrafting"))
    {
        const auto* CraftId = FindFProperty<FNameProperty>(Frame->Node, TEXT("CraftID"));
        if (!Frame->Locals || !CraftId || !CraftId->HasAnyPropertyFlags(CPF_Parm) ||
            !FindPieCraftRecipe(*this, CraftId->GetPropertyValue_InContainer(Frame->Locals)))
        {
            return 0;
        }
    }
#endif
    const auto* Equipment = FindDeployedEquipmentRow(*this, CrafterGuid);
    const auto* Station = Equipment
        ? FindCraftRow<FCraftStationClassData>(CraftingStationDatabase, Equipment->EquipmentCraftingStationID)
        : nullptr;
    if (!Station)
    {
        return 0;
    }
    int64 Free = static_cast<int64>(Station->MaxSimProcesses) * (HasLabTech ? 2 : 1);
    for (const auto& Entry : CraftingQuery)
    {
        if (Entry.Value.CraftingStationGuid == CrafterGuid)
        {
            Free -= FMath::Max(0, Entry.Value.CraftingQuantity);
        }
    }
    return static_cast<int32>(FMath::Clamp<int64>(Free, 0, 9999));
}

bool AHideoutMaster::CheckCanFitSubstance(FName SubstanceID, float SubstanceAmount) {
    return PieOrdinaryCraft::IsEnabled(this) && FMath::IsFinite(SubstanceAmount) &&
        SubstanceAmount >= 0.0f && FindCraftRow<FSubstanceData>(SubstanceDatabase, SubstanceID) &&
        SubstanceAmount <= GetTotalStorageFreeSpace();
}

bool AHideoutMaster::CheckCanFitMix(FName MixGuid, float MixAmount) {
    FGuid Parsed;
    return FGuid::Parse(MixGuid.ToString(), Parsed) && CanStoreKnownMix(*this, Parsed, MixAmount);
}

bool AHideoutMaster::CanDeployEquipmentCount(const FName& EquipmentID, const int32& Quantity) {
    const auto* Row = PieOrdinaryCraft::IsEnabled(this) && Quantity > 0
        ? FindCraftRow<FHideoutEquipmentData>(EquipmentDatabase, EquipmentID) : nullptr;
    if (!Row)
    {
        return false;
    }
    const int64 After = static_cast<int64>(GetDeployedEqCount(EquipmentID)) + Quantity;
    return After <= MAX_int32 && (Row->QuantityLimit <= 0 || After <= Row->QuantityLimit);
}

void AHideoutMaster::CancelCraftingQuery(FGuid QueryGuid) {
    if (!PieOrdinaryCraft::IsEnabled(this) || !QueryGuid.IsValid() || PieOutputAttempt == QueryGuid ||
        PieCancellationInProgress.IsValid())
    {
        return;
    }
    TGuardValue<FGuid> Cancellation(PieCancellationInProgress, QueryGuid);
    if (const FCraftingQueryItem* Query = CraftingQuery.Find(QueryGuid))
    {
        const FName Recipe = Query->CraftID;
        const int32 Quantity = Query->CraftingQuantity;
        if (Quantity > 0 && FindPieCraftRecipe(*this, Recipe))
        {
            ReturnCraftingContents(Recipe, Quantity);
            CraftingQuery.Remove(QueryGuid);
            CraftingQueryPriority.Remove(QueryGuid);
            CraftingQueryChanged();
        }
        return;
    }
    if (MixingQuery.Contains(QueryGuid))
    {
        MixQueryCancelled(QueryGuid);
        MixingQueryChanged();
    }
}

void AHideoutMaster::AddSubstance(FName SubstanceID, float SubstanceAmount, bool SkipUpdate, float& Leftover) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }
    Leftover = FMath::IsFinite(SubstanceAmount) && SubstanceAmount > 0.0f ? SubstanceAmount : 0.0f;
    if (Leftover == 0.0f || !CheckCanFitSubstance(SubstanceID, SubstanceAmount))
    {
        return;
    }
    FStoredSubstanceData& Stock = StoredSubstances.FindOrAdd(SubstanceID);
    Stock.SubstanceID = SubstanceID;
    Stock.StoredAmount += SubstanceAmount;
    Leftover = 0.0f;
    if (!SkipUpdate)
    {
        SubstanceStorageChanged();
    }
}

void AHideoutMaster::AddMixingQueue(FMixingQueryItem MixQueryConfig) {
    if (!PieOrdinaryCraft::IsEnabled(this) || !MixQueryConfig.MixGuid.IsValid() ||
        !DeployedEquipment.Contains(MixQueryConfig.CraftingStationGuid) ||
        !FMath::IsFinite(MixQueryConfig.CraftingTimer) || MixQueryConfig.CraftingTimer <= 0.0f ||
        !FMath::IsFinite(MixQueryConfig.TimerIntervals) || MixQueryConfig.TimerIntervals <= 0.0f ||
        !FMath::IsFinite(MixQueryConfig.BatchSizes) || MixQueryConfig.BatchSizes <= 0.0f ||
        !FMath::IsFinite(MixQueryConfig.MixingGrams) || MixQueryConfig.MixingGrams <= 0.0f)
    {
        return;
    }

    const FGuid QueryGuid = MixQueryConfig.QueryGuid.IsValid() ? MixQueryConfig.QueryGuid : FGuid::NewGuid();
    if (!MixingQuery.Contains(QueryGuid))
    {
        MixQueryConfig.QueryGuid = QueryGuid;
        MixingQuery.Add(QueryGuid, MoveTemp(MixQueryConfig));
        MixingQueryChanged();
    }
}

void AHideoutMaster::AddMix(FGuid MixGuid, float MixAmount, bool SkipUpdate) {
    if (MixAmount > 0.0f && CanStoreKnownMix(*this, MixGuid, MixAmount))
    {
        FStoredSubstanceData& Stock = StoredMixes.FindOrAdd(MixGuid);
        Stock.MixGuid = MixGuid;
        Stock.StoredAmount += MixAmount;
        if (!SkipUpdate)
        {
            SubstanceStorageChanged();
        }
    }
}

FGuid AHideoutMaster::AddDeployedEquipment(FHideoutDeployedEqData EqData, FGuid GuidOverride, int32 Quantity) {
    // Each record represents one deployed actor and its inventory identity.
    if (Quantity != 1 || !CanDeployEquipmentCount(EqData.EquipmentID, Quantity))
    {
        return {};
    }
    const FGuid Id = GuidOverride.IsValid() ? GuidOverride : FGuid::NewGuid();
    if (DeployedEquipment.Contains(Id))
    {
        return {};
    }
    ++DeployedEqQuantities.FindOrAdd(EqData.EquipmentID);
    DeployedEquipment.Add(Id, MoveTemp(EqData));
    UpdateEquipmentProperties();
    return Id;
}

void AHideoutMaster::AddCraftingQueue(FName RecipieID, FGuid CraftingStationGuid, int32 Quantity, float EqSpeedMultiplier, bool InsertFirst) {
    if (!PieOrdinaryCraft::IsEnabled(this) || Quantity <= 0 || !CraftingStationGuid.IsValid() ||
        !DeployedEquipment.Contains(CraftingStationGuid))
    {
        return;
    }
    const auto* Recipe = FindPieCraftRecipe(*this, RecipieID);
    if (!Recipe)
    {
        return;
    }
    const FGuid Duplicate = CraftFillDuplicated && !InsertFirst
        ? GetCraftDuplicate(RecipieID, CraftingStationGuid) : FGuid();
    if (FCraftingQueryItem* Existing = CraftingQuery.Find(Duplicate))
    {
        if (Existing->CraftingQuantity <= 0 || Existing->CraftingQuantity > MAX_int32 - Quantity)
        {
            return;
        }
        Existing->CraftingQuantity += Quantity;
    }
    else
    {
        FCraftingQueryItem Item;
        Item.CraftID = RecipieID;
        Item.CraftingStationGuid = CraftingStationGuid;
        Item.CraftGuid = FGuid::NewGuid();
        Item.CraftingTimer = GetLotDuration(*this, *Recipe, CraftingStationGuid, EqSpeedMultiplier);
        Item.CraftingQuantity = Quantity;
        CraftingQuery.Add(Item.CraftGuid, Item);
        if (InsertFirst)
        {
            CraftingQueryPriority.Insert(Item.CraftGuid, 0);
        }
        else
        {
            CraftingQueryPriority.Add(Item.CraftGuid);
        }
    }
    CraftingQueryChanged();
}


