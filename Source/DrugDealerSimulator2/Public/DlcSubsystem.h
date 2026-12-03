#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=GameInstanceSubsystem -FallbackName=GameInstanceSubsystem
#include "DlcSubsystem.generated.h"

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UDlcSubsystem : public UGameInstanceSubsystem {
    GENERATED_BODY()
public:
    UDlcSubsystem();

    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool ShouldPerformDlcCheck();
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    TArray<FName> GetAvailableDlcs();
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool DoesDlcAbsenceBlockSaveGame(FName DlcRow);
    
    UFUNCTION(BlueprintCallable)
    void BP_ActivateDlcs(const TArray<FName>& DlcRowNames);
    
};

