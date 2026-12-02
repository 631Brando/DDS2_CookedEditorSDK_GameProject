#include "WorldTimeManager.h"
#include "Net/UnrealNetwork.h"
#include "PieOrdinaryCraft.h"

namespace
{
constexpr int32 MinutesPerHour = 60;
constexpr int32 MinutesPerDay = 24 * MinutesPerHour;
constexpr double PercentPerMinute = 100.0 / MinutesPerDay;
}

UWorldTimeManager::UWorldTimeManager(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    this->CurDayPercent = 0.00f;
    this->CurDayInt = 1;
}

void UWorldTimeManager::BeginPlay() {
    Super::BeginPlay();
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        SetComponentTickEnabled(true);
    }
}

void UWorldTimeManager::StartNewDay() {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        DayChanged(CurDayInt);
    }
}

void UWorldTimeManager::SkipTime(int32 Days, int32 Hours, int32 Minutes) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !FMath::IsFinite(CurDayPercent))
    {
        return;
    }

    const int64 AddedMinutes = static_cast<int64>(Days) * MinutesPerDay
        + static_cast<int64>(Hours) * MinutesPerHour + Minutes;
    const double NewPercent = static_cast<double>(CurDayPercent) + AddedMinutes * PercentPerMinute;
    const int64 DaysCrossed = FMath::FloorToInt64(NewPercent / 100.0 + 1.e-7);
    const int64 NewDay = CurDayInt + DaysCrossed;
    if (NewDay < 1 || NewDay > MAX_int32)
    {
        return;
    }

    CurDayInt = static_cast<int32>(NewDay);
    if (DaysCrossed > 0)
    {
        DayChanged(CurDayInt);
    }
    CurDayPercent = static_cast<float>(FMath::Max(0.0, NewPercent - DaysCrossed * 100.0));
}

void UWorldTimeManager::SetGlobalTimeMultiplier(float NewMultiplier) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && FMath::IsFinite(NewMultiplier) && NewMultiplier >= 0.0f)
    {
        GlobalTimeMultiplier = NewMultiplier;
    }
}

void UWorldTimeManager::SetClockTime(int32 Hour, int32 Minute, int32 Day) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) ||
        Hour < 0 || Hour >= 24 || Minute < 0 || Minute >= MinutesPerHour || Day < 1)
    {
        return;
    }

    CurDayPercent = static_cast<float>((Hour * MinutesPerHour + Minute) * PercentPerMinute);
    CurDayInt = Day;
}

float UWorldTimeManager::GetCurTimePercent() {
    return PieOrdinaryCraft::IsEnabled(GetOwner()) ? CurDayPercent : 0.0f;
}

void UWorldTimeManager::GetCurClockTime(int32& CurHour, int32& CurMinute, int32& Day) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !FMath::IsFinite(CurDayPercent))
    {
        return;
    }

    const double Percent = FMath::Clamp(static_cast<double>(CurDayPercent), 0.0, 100.0);
    const int32 TotalMinutes = FMath::Min(FMath::FloorToInt(Percent / PercentPerMinute + 0.0001), MinutesPerDay - 1);
    CurHour = TotalMinutes / MinutesPerHour;
    CurMinute = TotalMinutes % MinutesPerHour;
    Day = CurDayInt;
}

void UWorldTimeManager::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) {
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || GlobalTimeMultiplier == 0.0f)
    {
        return;
    }

    const double NewPercent = CurDayPercent + static_cast<double>(DeltaTime) * GlobalTimeMultiplier
        * PercentPerMinute / 60.0;
    if (NewPercent >= 100.0)
    {
        if (CurDayInt < MAX_int32)
        {
            ++CurDayInt;
            CurDayPercent = 0.0f;
        }
        return;
    }
    CurDayPercent = static_cast<float>(NewPercent);
}

void UWorldTimeManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    
    DOREPLIFETIME(UWorldTimeManager, CurDayPercent);
    DOREPLIFETIME(UWorldTimeManager, CurDayInt);
}


