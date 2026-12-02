#include "PlayerCharacterMaster.h"
#include "BlueprintCPPHelperLibrary.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "PieOrdinaryCraft.h"

APlayerCharacterMaster::APlayerCharacterMaster(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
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


