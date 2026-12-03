#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=BlueprintFunctionLibrary -FallbackName=BlueprintFunctionLibrary
#include "Input/Events.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=SlateCore -ObjectName=KeyEvent -FallbackName=KeyEvent
#include "Templates/SubclassOf.h"
#include "HintBrowsingLibrary.generated.h"

class UUserWidget;
class UWidget;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UHintBrowsingLibrary : public UBlueprintFunctionLibrary {
    GENERATED_BODY()
public:
    UHintBrowsingLibrary();

    UFUNCTION(BlueprintCallable)
    static void StopBrowsingHints(bool bRestoreFocus);
    
    UFUNCTION(BlueprintCallable)
    static void ShowWhileHintsToBrowse(UWidget* Prompt, UUserWidget* Root, TSubclassOf<UUserWidget> HintClass);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool IsBrowsingHints();
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool HasHintsToBrowse(UUserWidget* Root, TSubclassOf<UUserWidget> HintClass);
    
    UFUNCTION(BlueprintCallable)
    static bool HandleHintBrowsingKey(UUserWidget* Root, const FKeyEvent& KeyEvent, TSubclassOf<UUserWidget> HintClass);
    
};

