#include "PlayerCharacterMaster.h"
#include "BlueprintCPPHelperLibrary.h"
#include "Blueprint/UserWidget.h"
#include "CartelManagerComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "InventoryComponent.h"
#include "PieOrdinaryCraft.h"
#include "SkeletalMeshComponentBudgeted.h"
#include "UObject/UnrealType.h"

namespace
{
bool IsStandalonePieSwapPlayer(const APlayerCharacterMaster* Player)
{
#if WITH_EDITOR
    const UWorld* World = IsValid(Player) ? Player->GetWorld() : nullptr;
    return World && World->WorldType == EWorldType::PIE && World->GetNetMode() == NM_Standalone &&
        Player->HasAuthority() && Cast<APlayerController>(Player->GetController()) &&
        Player->IsLocallyControlled();
#else
    return false;
#endif
}

APlayerCharacterMaster* GetPieSwapPlayer(const UUserWidget* Context)
{
    APlayerController* Controller = IsValid(Context) ? Context->GetOwningPlayer() : nullptr;
    auto* Player = Controller ? Cast<APlayerCharacterMaster>(Controller->GetPawn()) : nullptr;
    return IsStandalonePieSwapPlayer(Player) && Context->GetWorld() == Player->GetWorld() ? Player : nullptr;
}

bool CanRouteInventory(const APlayerCharacterMaster* Player, const UInventoryComponent* Inventory)
{
    return IsStandalonePieSwapPlayer(Player) && IsValid(Inventory) &&
        Inventory->GetWorld() == Player->GetWorld() && IsValid(Inventory->GetOwner()) &&
        Inventory->GetOwner()->HasAuthority() &&
        (!Inventory->IsPlayerInventory || Inventory->GetOwner() == Player);
}

bool CanRoutePlayerInventory(const APlayerCharacterMaster* Player, const UInventoryComponent* Inventory)
{
    return CanRouteInventory(Player, Inventory) && Inventory->IsPlayerInventory &&
        Inventory->GetOwner() == Player;
}

UCartelManagerComponent* GetPieWardrobeCartel(const APlayerCharacterMaster& Player)
{
    auto* GameMode = Player.GetWorld()->GetAuthGameMode();
    return GameMode ? GameMode->FindComponentByClass<UCartelManagerComponent>() : nullptr;
}

bool MatchesPayload(UInventoryComponent& Inventory, const FInventoryGridData& WidgetCell,
    const FInventoryObjectData* Actual)
{
    return WidgetCell.Occupied && Actual && Actual->StackGuid.IsValid() &&
        WidgetCell.ObjectData.StackGuid == Actual->StackGuid &&
        WidgetCell.ObjectData.CurStack == Actual->CurStack &&
        Inventory.CompareItemsStackable(WidgetCell.ObjectData, *Actual);
}

bool MatchesGridStack(UInventoryComponent& Inventory, const FInventoryGridData& WidgetCell)
{
    const FInventoryObjectData& Drag = WidgetCell.ObjectData;
    const FInventoryObjectData* Actual = Inventory.StoredItems.Find(Drag.StackGuid);
    return MatchesPayload(Inventory, WidgetCell, Actual) && Drag.IndexPlacement == Actual->IndexPlacement &&
        Inventory.AssignedIndexes.FindRef(Actual->IndexPlacement) == Drag.StackGuid;
}
}

// Beta build 26966570 (UE4SS UHT dump) gives the player character a budgeted mesh as CharacterMesh0,
// the same change as ABaseNPC. The public build did not, which is why this was plain
// Super(ObjectInitializer) before 2026-11-29; the cooked player Blueprint's CharacterMesh0 template
// is a USkeletalMeshComponentBudgeted, so the native default subobject has to match it.
APlayerCharacterMaster::APlayerCharacterMaster(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer.SetDefaultSubobjectClass<USkeletalMeshComponentBudgeted>(TEXT("CharacterMesh0"))) {
}

bool APlayerCharacterMaster::TrySwapOntoStack(UUserWidget* Context, FName SourceType, FName DraggedSlotID, FInventoryGridData Dragged, UInventoryComponent* DraggedFrom, UInventoryComponent* TargetInventory, FInventoryGridData Target) {
    const APlayerCharacterMaster* Player = GetPieSwapPlayer(Context);
    if (!CanRouteInventory(Player, DraggedFrom) || !CanRouteInventory(Player, TargetInventory) ||
        !MatchesGridStack(*TargetInventory, Target))
    {
        return false;
    }

    if (MatchesGridStack(*DraggedFrom, Dragged))
    {
        return DraggedFrom->SwapStacksWith(TargetInventory, Dragged.ObjectData.StackGuid, Target.ObjectData.StackGuid);
    }

    // A worn item is identified by the live contents of the named equipment slot.
    return DraggedFrom == TargetInventory && CanRoutePlayerInventory(Player, DraggedFrom) &&
        MatchesPayload(*DraggedFrom, Dragged, DraggedFrom->WornClothes.Find(DraggedSlotID)) &&
        DraggedFrom->SwapStackWithClothesSlot(DraggedSlotID, TargetInventory, Target.ObjectData.StackGuid);
}

bool APlayerCharacterMaster::TrySwapOntoSlot(UUserWidget* Context, FName SlotID, FName SourceType, FInventoryGridData Dragged, UInventoryComponent* DraggedFrom, bool bOldToCollection) {
    const APlayerCharacterMaster* Player = GetPieSwapPlayer(Context);
    return !bOldToCollection && CanRoutePlayerInventory(Player, DraggedFrom) &&
        MatchesGridStack(*DraggedFrom, Dragged) &&
        DraggedFrom->SwapStackWithClothesSlot(SlotID, DraggedFrom, Dragged.ObjectData.StackGuid);
}

void APlayerCharacterMaster::ServerSwapWithSlot_Implementation(FName SlotID, UInventoryComponent* StackInventory, FGuid StackGuid, bool bOldToCollection) {
    if (!bOldToCollection && CanRoutePlayerInventory(this, StackInventory))
    {
        StackInventory->SwapStackWithClothesSlot(SlotID, StackInventory, StackGuid);
    }
}

void APlayerCharacterMaster::ServerSwapStacks_Implementation(UInventoryComponent* InventoryA, FGuid StackA, UInventoryComponent* InventoryB, FGuid StackB) {
    if (CanRouteInventory(this, InventoryA) && CanRouteInventory(this, InventoryB))
    {
        InventoryA->SwapStacksWith(InventoryB, StackA, StackB);
    }
}

void APlayerCharacterMaster::ServerSwapSlotWithCollection_Implementation(FName SlotID, FGuid CollectionGuid) {
    if (!IsStandalonePieSwapPlayer(this) || !PieOrdinaryCraft::IsEnabled(this))
    {
        return;
    }
    const auto* InventoryProperty = FindFProperty<FObjectPropertyBase>(GetClass(), TEXT("BP_InventoryComponent"));
    auto* Inventory = InventoryProperty
        ? Cast<UInventoryComponent>(InventoryProperty->GetObjectPropertyValue_InContainer(this)) : nullptr;
    auto* Cartel = GetPieWardrobeCartel(*this);
    if (Cartel && CanRoutePlayerInventory(this, Inventory))
    {
        Inventory->SwapCollectionCloth(SlotID, *Cartel, CollectionGuid);
    }
}

void APlayerCharacterMaster::ServerSwapCollectionWithStack_Implementation(FGuid CollectionGuid, UInventoryComponent* StackInventory, FGuid StackGuid) {
    if (CanRoutePlayerInventory(this, StackInventory) && PieOrdinaryCraft::IsEnabled(this))
    {
        if (auto* Cartel = GetPieWardrobeCartel(*this))
        {
            StackInventory->SwapCollectionClothWithStack(*Cartel, CollectionGuid, StackGuid);
        }
    }
}

void APlayerCharacterMaster::RequestSwapWithSlot(FName SlotID, UInventoryComponent* StackInventory, FGuid StackGuid, bool bOldToCollection) {
    if (!bOldToCollection && CanRoutePlayerInventory(this, StackInventory))
    {
        ServerSwapWithSlot(SlotID, StackInventory, StackGuid, bOldToCollection);
    }
}

void APlayerCharacterMaster::RequestSwapStacks(UInventoryComponent* InventoryA, FGuid StackA, UInventoryComponent* InventoryB, FGuid StackB) {
    if (CanRouteInventory(this, InventoryA) && CanRouteInventory(this, InventoryB))
    {
        ServerSwapStacks(InventoryA, StackA, InventoryB, StackB);
    }
}

void APlayerCharacterMaster::RequestSwapSlotWithCollection(FName SlotID, FGuid CollectionGuid) {
    if (IsStandalonePieSwapPlayer(this) && PieOrdinaryCraft::IsEnabled(this))
    {
        ServerSwapSlotWithCollection(SlotID, CollectionGuid);
    }
}

void APlayerCharacterMaster::RequestSwapCollectionWithStack(FGuid CollectionGuid, UInventoryComponent* StackInventory, FGuid StackGuid) {
    if (CanRoutePlayerInventory(this, StackInventory) && PieOrdinaryCraft::IsEnabled(this))
    {
        ServerSwapCollectionWithStack(CollectionGuid, StackInventory, StackGuid);
    }
}

UTexture2D* APlayerCharacterMaster::CreateTextureFromBuffer(const TArray<uint8>& Buffer, int32 Width, int32 Height) {
    if (!PieOrdinaryCraft::IsRequested() || Width <= 0 || Height <= 0 ||
        static_cast<int64>(Width) * Height != Buffer.Num() / 4 || Buffer.Num() % 4 != 0)
    {
        return nullptr;
    }

    UTexture2D* Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8);
    if (!Texture || !Texture->GetPlatformData() || Texture->GetPlatformData()->Mips.IsEmpty())
    {
        return nullptr;
    }
    FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
    if (Mip.BulkData.GetBulkDataSize() != Buffer.Num())
    {
        return nullptr;
    }
    void* Pixels = Mip.BulkData.Lock(LOCK_READ_WRITE);
    if (!Pixels)
    {
        Mip.BulkData.Unlock();
        return nullptr;
    }
    FMemory::Memcpy(Pixels, Buffer.GetData(), Buffer.Num());
    Mip.BulkData.Unlock();
    Texture->UpdateResource();
    return Texture;
}

TArray<uint8> APlayerCharacterMaster::ConvertColorsToBytes(TArray<FColor> Colors, int32 Size) {
    return UBlueprintCPPHelperLibrary::ConvertColorsToBytes(MoveTemp(Colors), Size);
}

// modkit: see header comment - restores basic mouse look for editor/PIE testing. Polls raw mouse delta
// directly off the controller rather than binding through an Input Action/Mapping Context, so it doesn't
// depend on this project's Enhanced Input setup being wired correctly (or at all) for this class.
void APlayerCharacterMaster::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        float MouseDeltaX = 0.0f;
        float MouseDeltaY = 0.0f;
        PC->GetInputMouseDelta(MouseDeltaX, MouseDeltaY);

        AddControllerYawInput(MouseDeltaX * ModKitMouseSensitivity);
        // modkit: raw mouse Y delta is positive moving the mouse UP, but pitch input needs to be negative to
        // look up (screen-space Y vs. rotation direction are opposite) - the stock templates handle this via
        // a -1.0 scale on their "LookUp" axis mapping; negate it directly here since this reads raw deltas.
        AddControllerPitchInput(-MouseDeltaY * ModKitMouseSensitivity);
    }
}
