#include "DrugDealerSimulator2GameModeBase.h"
#include "CartelManagerComponent.h"
#include "DdsDeveloperSettings.h"
#include "Dds2GameSession.h"
#include "HideoutEquipmentData.h"
#include "ItemData.h"
#include "PieOrdinaryCraft.h"
#include "RamaSaveComponent.h"

ADrugDealerSimulator2GameModeBase::ADrugDealerSimulator2GameModeBase(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->GameSessionClass = ADds2GameSession::StaticClass();
}

void ADrugDealerSimulator2GameModeBase::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (PieOrdinaryCraft::IsEnabled(this))
    {
        if (auto* Rama = FindComponentByClass<URamaSaveComponent>())
        {
            Rama->RamaSaveEvent_ActorFullyLoaded.AddUniqueDynamic(this, &ThisClass::PostActorFullyLoaded);
        }
    }
}

void ADrugDealerSimulator2GameModeBase::PostActorFullyLoaded(URamaSaveComponent* RamaSaveComponent, const FString& LevelPackageName) {
    auto* Cartel = PieOrdinaryCraft::IsEnabled(this) ? FindComponentByClass<UCartelManagerComponent>() : nullptr;
    const auto* Settings = UDdsDeveloperSettings::Get();
    if (!Cartel || !Settings)
    {
        return;
    }

    const auto* Equipment = Cartel->EquipmentDatabase;
    if (!Settings->bPreserveInvalidHideoutEquipment && IsValid(Equipment) &&
        Equipment->GetRowStruct() == FHideoutEquipmentData::StaticStruct())
    {
        bool bRemoved = false;
        for (auto It = Cartel->EquipmentCollection.CreateIterator(); It; ++It)
        {
            if (!Equipment->GetRowMap().Contains(It.Key()))
            {
                It.RemoveCurrent();
                bRemoved = true;
            }
        }
        if (bRemoved)
        {
            Cartel->EquipmentCollectionChanged();
        }
    }

    const UDataTable* Items = Cartel->ClothesCollectionCartel.IsEmpty() ? nullptr : Settings->ItemDatabase.LoadSynchronous();
    if (IsValid(Items) && Items->GetRowStruct() == FItemData::StaticStruct())
    {
        bool bRemoved = false;
        for (auto It = Cartel->ClothesCollectionCartel.CreateIterator(); It; ++It)
        {
            if (!Items->GetRowMap().Contains(It.Value().ItemId))
            {
                Cartel->ClothesPrivateAssigns.Remove(It.Key());
                It.RemoveCurrent();
                bRemoved = true;
            }
        }
        if (bRemoved)
        {
            Cartel->ClothCollectionChanged();
        }
    }
}



