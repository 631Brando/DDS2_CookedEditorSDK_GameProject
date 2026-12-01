#include "HintBrowsingLibrary.h"
#include "Templates/SubclassOf.h"

UHintBrowsingLibrary::UHintBrowsingLibrary() {
}

void UHintBrowsingLibrary::StopBrowsingHints(bool bRestoreFocus) {
}

void UHintBrowsingLibrary::ShowWhileHintsToBrowse(UWidget* Prompt, UUserWidget* Root, TSubclassOf<UUserWidget> HintClass) {
}

bool UHintBrowsingLibrary::IsBrowsingHints() {
    return false;
}

bool UHintBrowsingLibrary::HasHintsToBrowse(UUserWidget* Root, TSubclassOf<UUserWidget> HintClass) {
    return false;
}

bool UHintBrowsingLibrary::HandleHintBrowsingKey(UUserWidget* Root, const FKeyEvent& KeyEvent, TSubclassOf<UUserWidget> HintClass) {
    return false;
}


