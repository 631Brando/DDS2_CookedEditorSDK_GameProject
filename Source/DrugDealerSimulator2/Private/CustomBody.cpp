#include "CustomBody.h"
#include "SkeletalMeshComponentBudgeted.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=AnimationBudgetAllocator -ObjectName=SkeletalMeshComponentBudgeted -FallbackName=SkeletalMeshComponentBudgeted
#include "Components/SceneComponent.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=SceneComponent -FallbackName=SceneComponent

ACustomBody::ACustomBody(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    this->SceneRoot = (USceneComponent*)RootComponent;
    this->BodyTop = CreateDefaultSubobject<USkeletalMeshComponentBudgeted>(TEXT("BodyTop"));
    this->BodyHat = CreateDefaultSubobject<USkeletalMeshComponentBudgeted>(TEXT("BodyHat"));
    this->BodyHead = CreateDefaultSubobject<USkeletalMeshComponentBudgeted>(TEXT("BodyHead"));
    this->BodyBottom = CreateDefaultSubobject<USkeletalMeshComponentBudgeted>(TEXT("BodyBottom"));
    this->BodyShoes = CreateDefaultSubobject<USkeletalMeshComponentBudgeted>(TEXT("BodyShoes"));
    this->BodySpecial = CreateDefaultSubobject<USkeletalMeshComponentBudgeted>(TEXT("BodySpecial"));
    this->BodyFacialHair = CreateDefaultSubobject<USkeletalMeshComponentBudgeted>(TEXT("BodyFacialHair"));
    this->BodyBackpack = CreateDefaultSubobject<USkeletalMeshComponentBudgeted>(TEXT("BodyBackpack"));
    this->BodySpecial->SetupAttachment(BodyTop);
    this->BodyFacialHair->SetupAttachment(BodyTop);
    this->BodyBackpack->SetupAttachment(BodyTop);
    this->BodyTop->SetupAttachment(RootComponent);
    this->BodyHat->SetupAttachment(BodyTop);
    this->BodyHead->SetupAttachment(BodyTop);
    this->BodyBottom->SetupAttachment(BodyTop);
    this->BodyShoes->SetupAttachment(BodyTop);
}

void ACustomBody::SetVisibilityBasedAnimTickOption(EVisibilityBasedAnimTickOption AnimTickOption) {
}

USkeletalMeshComponent* ACustomBody::GetBodyTop_Implementation() {
    return NULL;
}

USkeletalMeshComponent* ACustomBody::GetBodySpecial_Implementation() {
    return NULL;
}

USkeletalMeshComponent* ACustomBody::GetBodyShoes_Implementation() {
    return NULL;
}

USkeletalMeshComponent* ACustomBody::GetBodyPoseLeader_Implementation() {
    return NULL;
}

USkeletalMeshComponent* ACustomBody::GetBodyHead_Implementation() {
    return NULL;
}

USkeletalMeshComponent* ACustomBody::GetBodyHat_Implementation() {
    return NULL;
}

USkeletalMeshComponent* ACustomBody::GetBodyFacialHair_Implementation() {
    return NULL;
}

USkeletalMeshComponent* ACustomBody::GetBodyBottom_Implementation() {
    return NULL;
}

USkeletalMeshComponent* ACustomBody::GetBodyBackpack_Implementation() {
    return NULL;
}


