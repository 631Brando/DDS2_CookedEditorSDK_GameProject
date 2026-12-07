#include "Modules/ModuleManager.h"

#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

class FDDS2GameModule : public FDefaultGameModuleImpl
{
public:
    void StartupModule() override
    {
        if (FParse::Param(FCommandLine::Get(), TEXT("DDS2PIECookedClientStreaming")))
        {
            InitializeHandle = FWorldDelegates::OnPostWorldInitialization.AddRaw(this, &FDDS2GameModule::OnWorldInitialized);
            CleanupHandle = FWorldDelegates::OnWorldCleanup.AddRaw(this, &FDDS2GameModule::OnWorldCleanup);
        }
    }

    void ShutdownModule() override
    {
        FWorldDelegates::OnPostWorldInitialization.Remove(InitializeHandle);
        FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);
        for (const auto& Entry : SpawnHandles)
        {
            if (UWorld* World = Entry.Key.Get())
            {
                World->RemoveOnActorSpawnedHandler(Entry.Value);
            }
        }
    }

private:
    void OnWorldInitialized(UWorld* World, const UWorld::InitializationValues)
    {
        if (World->IsPlayInEditor())
        {
            SpawnHandles.Add(World, World->AddOnActorSpawnedHandler(
                FOnActorSpawned::FDelegate::CreateStatic(&FDDS2GameModule::OnActorSpawned)));
        }
    }

    void OnWorldCleanup(UWorld* World, bool, bool)
    {
        FDelegateHandle Handle;
        if (SpawnHandles.RemoveAndCopyValue(World, Handle))
        {
            World->RemoveOnActorSpawnedHandler(Handle);
        }
    }

    static void OnActorSpawned(AActor* Actor)
    {
        UWorld* World = Actor->GetWorld();
        if (Actor->GetClass() == APlayerController::StaticClass() && Actor->HasAnyFlags(RF_Transient)
            && Actor->HasAuthority()
            && World->IsNetMode(NM_Client) && World->GetWorldPartition())
        {
            // ULocalPlayer spawns a plain controller before the replicated controller arrives.
            // The temporary controller has a local authority role. The net-spawned controller
            // has its roles exchanged before this callback, even if it uses the base class.
            // The temporary view is at the origin, outside the host's active cells on Isla Sombra.
            // Retain the provider so the controller can unregister normally when it is replaced.
            CastChecked<APlayerController>(Actor)->bEnableStreamingSource = false;
            UE_LOG(LogTemp, Display, TEXT("DDS2 PIE: Disabled streaming on the temporary client controller in %s"), *World->GetName());
        }
    }

    FDelegateHandle InitializeHandle;
    FDelegateHandle CleanupHandle;
    TMap<TWeakObjectPtr<UWorld>, FDelegateHandle> SpawnHandles;
};

IMPLEMENT_PRIMARY_GAME_MODULE(FDDS2GameModule, DrugDealerSimulator2, DrugDealerSimulator2);
#else
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, DrugDealerSimulator2, DrugDealerSimulator2);
#endif
