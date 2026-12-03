#include "DdsDeveloperSettings.h"
#include "PieOrdinaryCraft.h"

UDdsDeveloperSettings::UDdsDeveloperSettings() {
    this->bPreserveInvalidHideoutEquipment = false;
}

UDdsDeveloperSettings* UDdsDeveloperSettings::Get() {
    return PieOrdinaryCraft::IsRequested() ? GetMutableDefault<UDdsDeveloperSettings>() : nullptr;
}


