#include "DlcSubsystem.h"

UDlcSubsystem::UDlcSubsystem() {
}

bool UDlcSubsystem::ShouldPerformDlcCheck() {
    return false;
}

TArray<FName> UDlcSubsystem::GetAvailableDlcs() {
    return TArray<FName>();
}

bool UDlcSubsystem::DoesDlcAbsenceBlockSaveGame(FName DlcRow) {
    return false;
}

void UDlcSubsystem::BP_ActivateDlcs(const TArray<FName>& DlcRowNames) {
}


