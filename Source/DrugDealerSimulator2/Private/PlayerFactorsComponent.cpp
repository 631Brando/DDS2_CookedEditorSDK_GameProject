#include "PlayerFactorsComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataTable.h"
#include "FactorStatusData.h"
#include "PieOrdinaryCraft.h"

namespace
{
const FFactorStatusData* FindFactor(const UPlayerFactorsComponent& Component, FName Status)
{
    return !Status.IsNone() && Component.FactorStatusDatabase &&
        Component.FactorStatusDatabase->GetRowStruct() == FFactorStatusData::StaticStruct()
        ? Component.FactorStatusDatabase->FindRow<FFactorStatusData>(Status, TEXT("PIE factor"), false) : nullptr;
}

float FactorTimeLeft(const FFactorStatusDoseData& Dose, const FFactorStatusData& Factor)
{
    if (!FMath::IsFinite(Dose.DoseTimer) || !FMath::IsFinite(Factor.StatusTotalTimeout) ||
        !FMath::IsFinite(Dose.DoseAmount) || Dose.DoseAmount <= 0.0f)
    {
        return 0.0f;
    }
    return FMath::Max(Factor.StatusTotalTimeout - FMath::Max(Dose.DoseTimer, 0.0f), 0.0f);
}

double FactorStrength(const FFactorStatusDoseData& Dose, const FFactorStatusData& Factor)
{
    if (FactorTimeLeft(Dose, Factor) <= 0.0f)
    {
        return 0.0;
    }
    if (!Factor.StrengthTimeDistribution)
    {
        return Dose.DoseAmount;
    }

    float Start = 0.0f;
    float End = 0.0f;
    Factor.StrengthTimeDistribution->GetTimeRange(Start, End);
    const float Progress = FMath::Clamp(Dose.DoseTimer / Factor.StatusTotalTimeout, 0.0f, 1.0f);
    const float Weight = Factor.StrengthTimeDistribution->GetFloatValue(FMath::Lerp(Start, End, Progress));
    return FMath::IsFinite(Weight) ? static_cast<double>(Dose.DoseAmount) * FMath::Max(Weight, 0.0f) : 0.0;
}
}

UPlayerFactorsComponent::UPlayerFactorsComponent(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickInterval = 1.0f;
    this->FactorStatusDatabase = NULL;
}

void UPlayerFactorsComponent::BeginPlay() {
    Super::BeginPlay();
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        SetComponentTickEnabled(true);
    }
}

void UPlayerFactorsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) {
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || FactorDoses.IsEmpty() || DeltaTime <= 0.0f)
    {
        return;
    }
    TSet<FName> Expired;
    for (FFactorStatusDoseData& Dose : FactorDoses)
    {
        Dose.DoseTimer += DeltaTime;
    }
    FactorDoses.RemoveAll([this, &Expired](const FFactorStatusDoseData& Dose)
    {
        const FFactorStatusData* Factor = FindFactor(*this, Dose.StatusID);
        if (Factor && FactorTimeLeft(Dose, *Factor) > 0.0f)
        {
            return false;
        }
        Expired.Add(Dose.StatusID);
        return true;
    });
    for (FName Status : Expired)
    {
        if (GetCurrentFactorDose(Status) == 0.0f)
        {
            FactorStatusChanged(Status, false);
        }
    }
    FactorListChanged();
}

void UPlayerFactorsComponent::RemoveFactorDose(FName FactorStatusID, float Dose) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !FMath::IsFinite(Dose) || Dose <= 0.0f ||
        GetCurrentFactorDose(FactorStatusID) == 0.0f)
    {
        return;
    }
    for (int32 Index = 0; Index < FactorDoses.Num() && Dose > 0.0f;)
    {
        FFactorStatusDoseData& Current = FactorDoses[Index];
        if (Current.StatusID != FactorStatusID)
        {
            ++Index;
        }
        else if (Current.DoseAmount <= Dose)
        {
            Dose -= Current.DoseAmount;
            FactorDoses.RemoveAt(Index);
        }
        else
        {
            Current.DoseAmount -= Dose;
            break;
        }
    }
    if (GetCurrentFactorDose(FactorStatusID) == 0.0f)
    {
        FactorStatusChanged(FactorStatusID, false);
    }
    FactorListChanged();
}

TArray<FFactorStatusListItem> UPlayerFactorsComponent::GetFactorStatusList(bool FilterHidden) {
    TArray<FFactorStatusListItem> Statuses;
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return Statuses;
    }

    TMap<FName, int32> Indices;
    for (const FFactorStatusDoseData& Dose : FactorDoses)
    {
        const FFactorStatusData* Factor = FindFactor(*this, Dose.StatusID);
        if (!Factor || (FilterHidden && Factor->HiddenStatus))
        {
            continue;
        }
        const float TimeLeft = FactorTimeLeft(Dose, *Factor);
        if (TimeLeft <= 0.0f)
        {
            continue;
        }
        int32* Index = Indices.Find(Dose.StatusID);
        if (!Index)
        {
            Index = &Indices.Add(Dose.StatusID, Statuses.AddDefaulted());
        }
        FFactorStatusListItem& Item = Statuses[*Index];
        Item.StatusID = Dose.StatusID;
        Item.TimeLeft = FMath::Max(Item.TimeLeft, TimeLeft);
        Item.CurTotalDose = static_cast<float>(FMath::Min(static_cast<double>(Item.CurTotalDose) + Dose.DoseAmount, static_cast<double>(MAX_flt)));
        Item.CurTotalPower = static_cast<float>(FMath::Min(Item.CurTotalPower + FactorStrength(Dose, *Factor), static_cast<double>(MAX_flt)));
    }
    return Statuses;
}

float UPlayerFactorsComponent::GetCurrentFactorPower(FName FactorStatusID) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || FactorStatusID.IsNone())
    {
        return 0.0f;
    }

    double Power = 0.0;
    for (const FFactorStatusDoseData& Dose : FactorDoses)
    {
        const FFactorStatusData* Factor = FindFactor(*this, Dose.StatusID);
        if (Factor)
        {
            const float Multiplier = Dose.StatusID == FactorStatusID ? 1.0f : Factor->Substatuses.FindRef(FactorStatusID);
            if (Multiplier > 0.0f && FMath::IsFinite(Multiplier))
            {
                Power += FactorStrength(Dose, *Factor) * Multiplier;
            }
        }
    }
    return static_cast<float>(FMath::Min(Power, static_cast<double>(MAX_flt)));
}

float UPlayerFactorsComponent::GetCurrentFactorDose(FName FactorStatusID) {
    const FFactorStatusData* Factor = PieOrdinaryCraft::IsEnabled(GetOwner()) ? FindFactor(*this, FactorStatusID) : nullptr;
    double Total = 0.0;
    if (Factor)
    {
        for (const FFactorStatusDoseData& Dose : FactorDoses)
        {
            if (Dose.StatusID == FactorStatusID && FactorTimeLeft(Dose, *Factor) > 0.0f)
            {
                Total += Dose.DoseAmount;
            }
        }
    }
    return static_cast<float>(FMath::Min(Total, static_cast<double>(MAX_flt)));
}



void UPlayerFactorsComponent::AddFactorDose(FName FactorStatusID, float Dose) {
    const FFactorStatusData* Factor = PieOrdinaryCraft::IsEnabled(GetOwner()) ? FindFactor(*this, FactorStatusID) : nullptr;
    if (!Factor || !FMath::IsFinite(Dose) || Dose <= 0.0f ||
        !FMath::IsFinite(Factor->StatusTotalTimeout) || Factor->StatusTotalTimeout <= 0.0f)
    {
        return;
    }

    const bool PreviouslyActive = GetCurrentFactorDose(FactorStatusID) > 0.0f;
    if (!Factor->AccumulateDoses)
    {
        FactorDoses.RemoveAll([FactorStatusID](const FFactorStatusDoseData& Current)
        {
            return Current.StatusID == FactorStatusID;
        });
    }
    FFactorStatusDoseData& Entry = FactorDoses.AddDefaulted_GetRef();
    Entry.StatusID = FactorStatusID;
    Entry.DoseAmount = Dose;
    if (!PreviouslyActive)
    {
        FactorStatusChanged(FactorStatusID, true);
    }
    FactorListChanged();
}


