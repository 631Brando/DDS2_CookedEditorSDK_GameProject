#include "DrugDealerSimulator2GameModeBase.h"
#include "Dds2GameSession.h"

ADrugDealerSimulator2GameModeBase::ADrugDealerSimulator2GameModeBase(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->GameSessionClass = ADds2GameSession::StaticClass();
}

void ADrugDealerSimulator2GameModeBase::PostActorFullyLoaded(URamaSaveComponent* RamaSaveComponent, const FString& LevelPackageName) {
}



