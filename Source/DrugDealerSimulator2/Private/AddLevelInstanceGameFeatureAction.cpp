#include "AddLevelInstanceGameFeatureAction.h"
#include "Engine/Engine.h"
#include "Engine/LevelStreamingDynamic.h"
#include "GameFeaturesSubsystem.h"
#include "NavigationSystem.h"
#include "PieOrdinaryCraft.h"

UAddLevelInstanceGameFeatureAction::UAddLevelInstanceGameFeatureAction() {
    this->bRuntimeFeatureActionActivation = false;
    this->bServerSideOnly = false;
    this->bShouldRebuildNavigationPostLoad = false;
}

void UAddLevelInstanceGameFeatureAction::OnGameFeatureActivating(FGameFeatureActivatingContext& Context)
{
    if (!PieOrdinaryCraft::IsRequested() || !GEngine || LevelToModify.IsNull() || LevelToInject.IsNull())
    {
        return;
    }
    for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
    {
        UWorld* World = WorldContext.World();
        if (!World || World->WorldType != EWorldType::PIE || World->GetNetMode() != NM_Standalone ||
            !Context.ShouldApplyToWorldContext(WorldContext))
        {
            continue;
        }
        const FName WorldName = World->GetPackage()->GetFName();
        const FString SourcePackage = UWorld::StripPIEPrefixFromPackageName(WorldName.ToString(), World->StreamingLevelsPrefix);
        if (WorldsInstances.Contains(WorldName) || SourcePackage != LevelToModify.ToSoftObjectPath().GetLongPackageName())
        {
            continue;
        }
        bool bStarted = false;
        ULevelStreamingDynamic* Stream = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(
            World, LevelToInject, RelativeTransform, bStarted);
        if (bStarted && Stream)
        {
            WorldsInstances.Add(WorldName, Stream);
            Stream->OnLevelShown.AddUniqueDynamic(this, &ThisClass::OnLevelInstanceShown);
        }
    }
}

void UAddLevelInstanceGameFeatureAction::OnGameFeatureDeactivating(FGameFeatureDeactivatingContext& Context)
{
    for (const auto& Entry : WorldsInstances)
    {
        ULevelStreamingDynamic* Stream = Entry.Value;
        if (IsValid(Stream))
        {
            Stream->OnLevelShown.RemoveDynamic(this, &ThisClass::OnLevelInstanceShown);
            Stream->SetIsRequestingUnloadAndRemoval(true);
        }
    }
    WorldsInstances.Reset();
}

void UAddLevelInstanceGameFeatureAction::OnLevelInstanceShown() {
    if (!PieOrdinaryCraft::IsRequested())
    {
        return;
    }
    for (const auto& Entry : WorldsInstances)
    {
        ULevelStreamingDynamic* Stream = Entry.Value;
        if (IsValid(Stream) && Stream->IsLevelVisible())
        {
            Stream->OnLevelShown.RemoveDynamic(this, &ThisClass::OnLevelInstanceShown);
            if (bShouldRebuildNavigationPostLoad)
            {
                if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Stream->GetWorld()))
                {
                    Navigation->Build();
                }
            }
        }
    }
}


