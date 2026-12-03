#include "PlayerCharacterMaster.h"
#include "SkeletalMeshComponentBudgeted.h"
#include "GameFramework/PlayerController.h"

// Beta build 26966570 (UE4SS UHT dump) gives the player character a budgeted mesh as CharacterMesh0,
// the same change as ABaseNPC. The public build did not, which is why this was plain
// Super(ObjectInitializer) before 2026-11-29; the cooked player Blueprint's CharacterMesh0 template
// is a USkeletalMeshComponentBudgeted, so the native default subobject has to match it.
APlayerCharacterMaster::APlayerCharacterMaster(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer.SetDefaultSubobjectClass<USkeletalMeshComponentBudgeted>(TEXT("CharacterMesh0"))) {
}

bool APlayerCharacterMaster::TrySwapOntoStack(UUserWidget* Context, FName SourceType, FName DraggedSlotID, FInventoryGridData Dragged, UInventoryComponent* DraggedFrom, UInventoryComponent* TargetInventory, FInventoryGridData Target) {
    return false;
}

bool APlayerCharacterMaster::TrySwapOntoSlot(UUserWidget* Context, FName SlotID, FName SourceType, FInventoryGridData Dragged, UInventoryComponent* DraggedFrom, bool bOldToCollection) {
    return false;
}

void APlayerCharacterMaster::ServerSwapWithSlot_Implementation(FName SlotID, UInventoryComponent* StackInventory, FGuid StackGuid, bool bOldToCollection) {
}

void APlayerCharacterMaster::ServerSwapStacks_Implementation(UInventoryComponent* InventoryA, FGuid StackA, UInventoryComponent* InventoryB, FGuid StackB) {
}

void APlayerCharacterMaster::ServerSwapSlotWithCollection_Implementation(FName SlotID, FGuid CollectionGuid) {
}

void APlayerCharacterMaster::ServerSwapCollectionWithStack_Implementation(FGuid CollectionGuid, UInventoryComponent* StackInventory, FGuid StackGuid) {
}

void APlayerCharacterMaster::RequestSwapWithSlot(FName SlotID, UInventoryComponent* StackInventory, FGuid StackGuid, bool bOldToCollection) {
}

void APlayerCharacterMaster::RequestSwapStacks(UInventoryComponent* InventoryA, FGuid StackA, UInventoryComponent* InventoryB, FGuid StackB) {
}

void APlayerCharacterMaster::RequestSwapSlotWithCollection(FName SlotID, FGuid CollectionGuid) {
}

void APlayerCharacterMaster::RequestSwapCollectionWithStack(FGuid CollectionGuid, UInventoryComponent* StackInventory, FGuid StackGuid) {
}

UTexture2D* APlayerCharacterMaster::CreateTextureFromBuffer(const TArray<uint8>& Buffer, int32 Width, int32 Height) {
    return NULL;
}

TArray<uint8> APlayerCharacterMaster::ConvertColorsToBytes(TArray<FColor> Colors, int32 Size) {
    return TArray<uint8>();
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
