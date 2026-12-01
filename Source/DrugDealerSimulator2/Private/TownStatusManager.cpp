#include "TownStatusManager.h"
#include "Engine/DataTable.h"
#include "PieOrdinaryCraft.h"
#include "TownData.h"

ATownStatusManager::ATownStatusManager(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->DrugDatabase = NULL;
    this->TownDatabase = NULL;
    this->CurTownReputationLevel = 0.00f;
}



void ATownStatusManager::SetDrugSaleEnabled(FName DrugID, bool IsEnabled) {
}

void ATownStatusManager::SetDrugPrice(FName DrugID, int32 DrugPrice) {
}

void ATownStatusManager::SetDrugDemand(FName DrugID, FName DistrictID, float DemandAmount, bool ForceCreate) {
}

void ATownStatusManager::RemoveDrugDemand(FName DrugID, FName DistrictID, float DemandAmount) {
}

bool ATownStatusManager::HasDrugOffer() {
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
    return false;
}

int32 ATownStatusManager::GetDrugPrice(FName DrugID) {
    return 0;
}

float ATownStatusManager::GetDrugMultiplier(FName DrugID) {
    return 0.0f;
}

void ATownStatusManager::GetDrugDemandList(FName DistrictID, TArray<FDrugDemandListResult>& OutList) {
}

float ATownStatusManager::GetDrugDemand(FName DrugID, FName DistrictID) {
    return 0.0f;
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
    const float MaxValue = Levels.Last().LevelPointPool + FMath::Max(Town->ReputationOverflowMax, 0.0f);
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
    return 0.0f;
}

void ATownStatusManager::AddDrugDemand(FName DrugID, FName DistrictID, float DemandAmount, bool ForceCreate) {
}


