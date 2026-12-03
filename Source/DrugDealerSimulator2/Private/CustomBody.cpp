#include "CustomBody.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SkeletalMeshComponentBudgeted.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=AnimationBudgetAllocator -ObjectName=SkeletalMeshComponentBudgeted -FallbackName=SkeletalMeshComponentBudgeted

namespace
{
bool UsePieBodyComponents(const ACustomBody& Body)
{
#if WITH_EDITOR
    static const bool Enabled = FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEInventoryTransfers")) &&
        FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEPlayerEquipment"));
    const UWorld* World = Body.GetWorld();
    return Enabled && World && World->WorldType == EWorldType::PIE && World->GetNetMode() == NM_Standalone &&
        Body.HasAuthority();
#else
    return false;
#endif
}
}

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
    this->BodyTop->SetupAttachment(RootComponent);
    this->BodyHat->SetupAttachment(BodyTop);
    this->BodyHead->SetupAttachment(BodyTop);
    this->BodyBottom->SetupAttachment(BodyTop);
    this->BodyShoes->SetupAttachment(BodyTop);
    this->BodySpecial->SetupAttachment(BodyTop);
    this->BodyFacialHair->SetupAttachment(BodyTop);
    this->BodyBackpack->SetupAttachment(BodyTop);
}

void ACustomBody::SetVisibilityBasedAnimTickOption(EVisibilityBasedAnimTickOption AnimTickOption)
{
    if (!UsePieBodyComponents(*this) || AnimTickOption > EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered)
    {
        return;
    }

    USkeletalMeshComponent* const BodyParts[] =
    {
        BodyTop, BodySpecial, BodyShoes, BodyHead, BodyHat, BodyFacialHair, BodyBottom, BodyBackpack,
    };
    for (USkeletalMeshComponent* Part : BodyParts)
    {
        if (IsValid(Part) && Part->GetOwner() == this)
        {
            Part->VisibilityBasedAnimTickOption = AnimTickOption;
        }
    }
}

USkeletalMeshComponent* ACustomBody::GetBodyTop_Implementation() {
    return UsePieBodyComponents(*this) ? BodyTop : nullptr;
}

USkeletalMeshComponent* ACustomBody::GetBodySpecial_Implementation() {
    return UsePieBodyComponents(*this) ? BodySpecial : nullptr;
}

USkeletalMeshComponent* ACustomBody::GetBodyShoes_Implementation() {
    return UsePieBodyComponents(*this) ? BodyShoes : nullptr;
}

USkeletalMeshComponent* ACustomBody::GetBodyPoseLeader_Implementation() {
    if (!UsePieBodyComponents(*this))
    {
        return nullptr;
    }
    USkeletalMeshComponent* Leader = nullptr;
    USkeletalMeshComponent* const Parts[] =
    {
        BodyTop, BodySpecial, BodyShoes, BodyHead, BodyHat, BodyFacialHair, BodyBottom, BodyBackpack,
    };
    for (const USkeletalMeshComponent* Part : Parts)
    {
        if (!IsValid(Part) || Part->GetOwner() != this || !Part->LeaderPoseComponent.IsValid())
        {
            continue;
        }
        auto* Candidate = Cast<USkeletalMeshComponent>(Part->LeaderPoseComponent.Get());
        if (!Candidate || Candidate->GetOwner() != this || (Leader && Leader != Candidate))
        {
            return nullptr;
        }
        Leader = Candidate;
    }
    return Leader;
}

USkeletalMeshComponent* ACustomBody::GetBodyHead_Implementation() {
    return UsePieBodyComponents(*this) ? BodyHead : nullptr;
}

USkeletalMeshComponent* ACustomBody::GetBodyHat_Implementation() {
    return UsePieBodyComponents(*this) ? BodyHat : nullptr;
}

USkeletalMeshComponent* ACustomBody::GetBodyFacialHair_Implementation() {
    return UsePieBodyComponents(*this) ? BodyFacialHair : nullptr;
}

USkeletalMeshComponent* ACustomBody::GetBodyBottom_Implementation() {
    return UsePieBodyComponents(*this) ? BodyBottom : nullptr;
}

USkeletalMeshComponent* ACustomBody::GetBodyBackpack_Implementation() {
    return UsePieBodyComponents(*this) ? BodyBackpack : nullptr;
}


