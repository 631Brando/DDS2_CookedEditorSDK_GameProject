#include "TownStatusManager.h"
#include "Engine/DataTable.h"
#include "PieOrdinaryCraft.h"
#include "TownData.h"

namespace
{
const FTownData* GetPieDemandTown(const ATownStatusManager& Manager)
{
    return PieOrdinaryCraft::IsEnabled(&Manager) && Manager.TownDatabase
        ? Manager.TownDatabase->FindRow<FTownData>(Manager.TownID, TEXT("Standalone PIE demand"), false)
        : nullptr;
}

float GetDemandLimit(const FTownData& Town, FName DrugID)
{
    const float Limit = Town.DemandPoolMaxPool.FindRef(DrugID);
    return FMath::IsFinite(Limit) && Limit > 0.0f ? Limit : 0.0f;
}

bool IsPricedWithoutDemandPool(const FTownData& Town, FName DrugID)
{
    return !DrugID.IsNone() && !Town.DemandPoolMaxPool.Contains(DrugID) &&
        Town.DefaultDrugPrice.FindRef(DrugID) > 0;
}
}

ATownStatusManager::ATownStatusManager(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->DrugDatabase = NULL;
    this->TownDatabase = NULL;
    this->CurTownReputationLevel = 0.00f;
}



void ATownStatusManager::SetDrugSaleEnabled(FName DrugID, bool IsEnabled) {
    const FTownData* Town = GetPieDemandTown(*this);
    const bool bHasDemandRow = Town && GetDemandLimit(*Town, DrugID) > 0.0f && DrugDemandLevel.Contains(DrugID);
    if (Town && (bHasDemandRow || IsPricedWithoutDemandPool(*Town, DrugID)) &&
        GetDrugSaleEnabled(DrugID) != IsEnabled)
    {
        DrugSaleEnabled.Add(DrugID, IsEnabled);
        TownDemandChanged();
    }
}

void ATownStatusManager::SetDrugPrice(FName DrugID, int32 DrugPrice) {
    const FTownData* Town = GetPieDemandTown(*this);
    if (Town && DrugPrice > 0 &&
        (Town->DefaultDrugPrice.Contains(DrugID) || GetDemandLimit(*Town, DrugID) > 0.0f) &&
        DrugPrice != GetDrugPrice(DrugID))
    {
        DrugPricesSet.Add(DrugID, DrugPrice);
        TownDemandChanged();
    }
}

void ATownStatusManager::SetDrugDemand(FName DrugID, FName DistrictID, float DemandAmount, bool ForceCreate) {
    const FTownData* Town = GetPieDemandTown(*this);
    if (!Town || !DistrictID.IsNone() || DrugID.IsNone() || !FMath::IsFinite(DemandAmount) || DemandAmount < 0.0f)
    {
        return;
    }
    const float Limit = GetDemandLimit(*Town, DrugID);
    const float* Previous = DrugDemandLevel.Find(DrugID);
    if (Limit <= 0.0f || (!Previous && !ForceCreate))
    {
        return;
    }

    const float Amount = FMath::Min(DemandAmount, Limit);
    if (!Previous || *Previous != Amount)
    {
        DrugDemandLevel.Add(DrugID, Amount);
        DrugSaleEnabled.FindOrAdd(DrugID, true);
        TownDemandChanged();
    }
}

void ATownStatusManager::RemoveDrugDemand(FName DrugID, FName DistrictID, float DemandAmount) {
    if (FMath::IsFinite(DemandAmount) && DemandAmount > 0.0f)
    {
        const float Remaining = FMath::Max(GetDrugDemand(DrugID, DistrictID) - DemandAmount, 0.0f);
        SetDrugDemand(DrugID, DistrictID, Remaining, false);
    }
}

bool ATownStatusManager::HasDrugOffer() {
    const FTownData* Town = GetPieDemandTown(*this);
    if (!Town)
    {
        return false;
    }
    for (const TPair<FName, float>& Entry : DrugDemandLevel)
    {
        if (Entry.Value > 0.0f && GetDemandLimit(*Town, Entry.Key) > 0.0f && DrugSaleEnabled.FindRef(Entry.Key))
        {
            return true;
        }
    }
    return false;
}

void ATownStatusManager::GetTownReputation(int32& ReputationLevel, float& ReputationValue) {
    if (PieOrdinaryCraft::IsEnabled(this) && PieTestReputationLevel != INDEX_NONE)
    {
        ReputationLevel = PieTestReputationLevel;
        ReputationValue = PieTestReputationValue;
    }
}

bool ATownStatusManager::SetPieReputationForTesting(int32 ReputationLevel, float ReputationValue)
{
    if (!PieOrdinaryCraft::IsEnabled(this) || TownID.IsNone() || ReputationLevel < 0 ||
        !FMath::IsFinite(ReputationValue) || ReputationValue < 0.0f)
    {
        return false;
    }
    PieTestReputationLevel = ReputationLevel;
    PieTestReputationValue = ReputationValue;
    TownRepChanged();
    return true;
}

bool ATownStatusManager::GetDrugSaleEnabled(FName DrugID) {
    const FTownData* Town = GetPieDemandTown(*this);
    if (!Town)
    {
        return false;
    }
    if (const bool* State = DrugSaleEnabled.Find(DrugID))
    {
        return *State;
    }
    // Wholesale orders can use an item priced by the town without a sector demand pool.
    return IsPricedWithoutDemandPool(*Town, DrugID);
}

int32 ATownStatusManager::GetDrugPrice(FName DrugID) {
    const FTownData* Town = GetPieDemandTown(*this);
    if (!Town)
    {
        return 0;
    }
    const int32* Price = DrugPricesSet.Find(DrugID);
    return Price ? *Price : Town->DefaultDrugPrice.FindRef(DrugID);
}

float ATownStatusManager::GetDrugMultiplier(FName DrugID) {
    const FTownData* Town = GetPieDemandTown(*this);
    if (!Town)
    {
        return 0.0f;
    }
    const FDrugDemandModifier* Modifier = Town->DefaultDrugDemandModifiers.Find(DrugID);
    return Modifier && FMath::IsFinite(Modifier->DemandModifier) ? 1.0f + Modifier->DemandModifier : 1.0f;
}

void ATownStatusManager::GetDrugDemandList(FName DistrictID, TArray<FDrugDemandListResult>& OutList) {
    if (!PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }
    OutList.Reset();
    const FTownData* Town = GetPieDemandTown(*this);
    if (!Town || !DistrictID.IsNone())
    {
        return;
    }
    TArray<FName> Products;
    DrugDemandLevel.GetKeys(Products);
    Products.Sort(FNameLexicalLess());
    for (FName DrugID : Products)
    {
        const float Limit = GetDemandLimit(*Town, DrugID);
        if (Limit <= 0.0f)
        {
            continue;
        }
        FDrugDemandListResult& Row = OutList.AddDefaulted_GetRef();
        Row.DrugID = DrugID;
        Row.DemandLevel = DrugDemandLevel.FindChecked(DrugID);
        Row.DrugEnabled = GetDrugSaleEnabled(DrugID);
        Row.DemandMax = Limit;
        Row.PriceSet = GetDrugPrice(DrugID);
        if (const FDrugDemandModifier* Modifier = Town->DefaultDrugDemandModifiers.Find(DrugID))
        {
            Row.DemandModifier = Modifier->DemandModifier;
            Row.CompetitionModifier = Modifier->CompetitionModifier;
            Row.CompetitionLevel = Modifier->CompetitionDemandLevel;
        }
    }
}

float ATownStatusManager::GetDrugDemand(FName DrugID, FName DistrictID) {
    return DistrictID.IsNone() && GetPieDemandTown(*this) ? DrugDemandLevel.FindRef(DrugID) : 0.0f;
}

void ATownStatusManager::ChangeTownReputation(float ReputationChange)
{
    if (!PieOrdinaryCraft::IsEnabled(this) || PieTestReputationLevel < 0 ||
        !FMath::IsFinite(ReputationChange) || ReputationChange <= 0.0f || !TownDatabase)
    {
        return;
    }

    const FTownData* Town = TownDatabase->FindRow<FTownData>(TownID, TEXT("Standalone PIE reputation"), false);
    if (!Town || !Town->bUsesReputationSystem || !Town->ReputationLevels.IsValidIndex(PieTestReputationLevel))
    {
        return;
    }

    const auto& Levels = Town->ReputationLevels;
    const float MaxValue = CalcMaxReputationPool();
    const float NewValue = FMath::Min(PieTestReputationValue + ReputationChange, MaxValue);
    if (!FMath::IsFinite(MaxValue) || NewValue <= PieTestReputationValue)
    {
        return;
    }

    int32 NewLevel = PieTestReputationLevel;
    while (Levels.IsValidIndex(NewLevel + 1) && NewValue >= Levels[NewLevel + 1].LevelPointPool)
    {
        ++NewLevel;
    }

    PieTestReputationLevel = NewLevel;
    PieTestReputationValue = NewValue;
    TownRepChanged();
}

float ATownStatusManager::CalcMaxReputationPool() {
    const FTownData* Town = GetPieDemandTown(*this);
    if (!Town || !Town->bUsesReputationSystem || Town->ReputationLevels.IsEmpty())
    {
        return 0.0f;
    }

    const float Maximum = Town->ReputationLevels.Last().LevelPointPool + FMath::Max(Town->ReputationOverflowMax, 0.0f);
    return FMath::IsFinite(Maximum) && Maximum > 0.0f ? Maximum : 0.0f;
}

void ATownStatusManager::AddDrugDemand(FName DrugID, FName DistrictID, float DemandAmount, bool ForceCreate) {
    const FTownData* Town = GetPieDemandTown(*this);
    if (!Town || !DistrictID.IsNone() || !FMath::IsFinite(DemandAmount) || DemandAmount <= 0.0f)
    {
        return;
    }
    const float Limit = GetDemandLimit(*Town, DrugID);
    if (Limit > 0.0f)
    {
        const float Previous = DrugDemandLevel.FindRef(DrugID);
        SetDrugDemand(DrugID, DistrictID, Previous + FMath::Min(DemandAmount, Limit - Previous), ForceCreate);
    }
}


