#pragma once
#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=LocalPlayerSubsystem -FallbackName=LocalPlayerSubsystem
#include "HeldItemPreviewSubsystem.generated.h"

class UUserWidget;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UHeldItemPreviewSubsystem : public ULocalPlayerSubsystem {
    GENERATED_BODY()
public:
    UHeldItemPreviewSubsystem();

    UFUNCTION(BlueprintCallable)
    void SetHeldItemPreview(UUserWidget* TransferOwner, UUserWidget* DragVisual);
    
    UFUNCTION(BlueprintCallable)
    void ClearHeldItemPreview(UUserWidget* TransferOwner);
    
};

