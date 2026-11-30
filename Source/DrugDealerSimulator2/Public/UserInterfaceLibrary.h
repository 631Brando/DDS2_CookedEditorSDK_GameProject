#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=BlueprintFunctionLibrary -FallbackName=BlueprintFunctionLibrary
#include "Types/SlateEnums.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=SlateCore -ObjectName=EOrientation -FallbackName=EOrientation
#include "Types/SlateEnums.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=SlateCore -ObjectName=EUINavigation -FallbackName=EUINavigation
#include "Blueprint/WidgetNavigation.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=UMG -ObjectName=CustomWidgetNavigationDelegate__DelegateSignature -FallbackName=CustomWidgetNavigationDelegateDelegate
#include "Templates/SubclassOf.h"
#include "UserInterfaceFocusVisualEventDelegate.h"
#include "UserInterfaceLibrary.generated.h"

class APlayerController;
class IInterface;
class UInterface;
class UButton;
class UInputAction;
class UMenuAnchor;
class UPanelWidget;
class UUserWidget;
class UWidget;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UUserInterfaceLibrary : public UBlueprintFunctionLibrary {
    GENERATED_BODY()
public:
    UUserInterfaceLibrary();

    UFUNCTION(BlueprintCallable)
    static void SuppressHoverTooltipsWhileMenuOpen(UMenuAnchor* Anchor);
    
    UFUNCTION(BlueprintCallable)
    static void ShowFloatingTooltipWhileFocused(UWidget* Anchor, UWidget* Tooltip, const FUserInterfaceFocusVisualEvent& OnShown, const FUserInterfaceFocusVisualEvent& OnHidden, float Gap, int32 ZOrder, UWidget* PlaceBelow, UWidget* PlaceBeside);
    
    UFUNCTION(BlueprintCallable)
    static void SetNavigationRulesCustomBoundary(UWidget* Widget, FCustomWidgetNavigationDelegate Delegate);
    
    UFUNCTION(BlueprintCallable)
    static bool PressButtonIfAvailable(UButton* Button);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool IsUsingGamepad(const UWidget* Widget);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool IsInsideUserWidgetOfClass(const UWidget* Widget, TSubclassOf<UUserWidget> WidgetClass);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool IsAnyKeyHeldForAction(APlayerController* PlayerController, const UInputAction* Action, bool bGamepadOnly);
    
    UFUNCTION(BlueprintCallable)
    static void HideFloatingTooltip(const UWidget* Anchor);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool HasFocusWithin(const UWidget* Widget);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static UUserWidget* GetOwningUserWidget(const UWidget* Widget);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static UWidget* FindShownWidgetWithInterface(UWidget* Root, TSubclassOf<UInterface> Interface);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static UWidget* FindPanelNavigationTarget(UWidget* Context, EUINavigation Direction, UWidget* OwnPanel, UWidget* LeftPanel, UWidget* RightPanel, UWidget* UpPanel, UWidget* DownPanel, UWidget* Otherwise);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static int32 FindNearestChildIndex(UPanelWidget* Panel, UWidget* Source, TEnumAsByte<EOrientation> Axis);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static UWidget* FindFirstFocusableDescendant(UWidget* Root);
    
};

