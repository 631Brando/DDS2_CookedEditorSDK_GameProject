#include "BaseNPC.h"
#include "SkeletalMeshComponentBudgeted.h"

// Beta build 26966570 (UE4SS UHT dump) gives this class a budgeted mesh as CharacterMesh0. The public
// build did not, which is why this was plain Super(ObjectInitializer) before 2026-11-29; with the plain
// class every cooked NPC Blueprint logs "Could not find template object for CharacterMesh0".
ABaseNPC::ABaseNPC(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer.SetDefaultSubobjectClass<USkeletalMeshComponentBudgeted>(TEXT("CharacterMesh0"))) {
}


