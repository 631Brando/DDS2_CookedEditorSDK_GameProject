#include "UserInterfaceLibrary.h"
#include "Templates/SubclassOf.h"

UUserInterfaceLibrary::UUserInterfaceLibrary() {
}

void UUserInterfaceLibrary::SuppressHoverTooltipsWhileMenuOpen(UMenuAnchor* Anchor) {
}

void UUserInterfaceLibrary::ShowFloatingTooltipWhileFocused(UWidget* Anchor, UWidget* Tooltip, const FUserInterfaceFocusVisualEvent& OnShown, const FUserInterfaceFocusVisualEvent& OnHidden, float Gap, int32 ZOrder, UWidget* PlaceBelow, UWidget* PlaceBeside, UWidget* KeepAbove) {
}

void UUserInterfaceLibrary::SetNavigationRulesCustomBoundary(UWidget* Widget, FCustomWidgetNavigationDelegate Delegate) {
}

void UUserInterfaceLibrary::ReleasePlayerInputKey(APlayerController* PlayerController, FKey Key) {
}

bool UUserInterfaceLibrary::PressButtonOnGamepadKey(const FKeyEvent& KeyEvent, FKey Key, UButton* Button) {
    return false;
}

bool UUserInterfaceLibrary::PressButtonIfAvailable(UButton* Button) {
    return false;
}

bool UUserInterfaceLibrary::IsUsingGamepad(const UWidget* Widget) {
    return false;
}

bool UUserInterfaceLibrary::IsInsideUserWidgetOfClass(const UWidget* Widget, TSubclassOf<UUserWidget> WidgetClass) {
    return false;
}

bool UUserInterfaceLibrary::IsAnyKeyHeldForAction(APlayerController* PlayerController, const UInputAction* Action, bool bGamepadOnly) {
    return false;
}

void UUserInterfaceLibrary::HideFloatingTooltip(const UWidget* Anchor) {
}

bool UUserInterfaceLibrary::HasFocusWithin(const UWidget* Widget) {
    return false;
}

UUserWidget* UUserInterfaceLibrary::GetOwningUserWidget(const UWidget* Widget) {
    return NULL;
}

bool UUserInterfaceLibrary::FocusShownWidgetOfClass(const UObject* WorldContext, TSubclassOf<UUserWidget> WidgetClass) {
    return false;
}

bool UUserInterfaceLibrary::FocusChildAt(UPanelWidget* Panel, int32 ChildIndex) {
    return false;
}

UWidget* UUserInterfaceLibrary::FindShownWidgetWithInterface(UWidget* Root, TSubclassOf<UInterface> Interface) {
    return NULL;
}

UWidget* UUserInterfaceLibrary::FindPanelNavigationTarget(UWidget* Context, EUINavigation Direction, UWidget* OwnPanel, UWidget* LeftPanel, UWidget* RightPanel, UWidget* UpPanel, UWidget* DownPanel, UWidget* Otherwise) {
    return NULL;
}

int32 UUserInterfaceLibrary::FindNearestChildIndex(UPanelWidget* Panel, UWidget* Source, TEnumAsByte<EOrientation> Axis) {
    return 0;
}

UWidget* UUserInterfaceLibrary::FindNavigationTargetInPanels(UWidget* Context, EUINavigation Direction, UWidget* FirstPanel, UWidget* SecondPanel, UWidget* Otherwise) {
    return NULL;
}

int32 UUserInterfaceLibrary::FindFocusedChildIndex(UPanelWidget* Panel) {
    return 0;
}

UWidget* UUserInterfaceLibrary::FindFirstFocusableDescendant(UWidget* Root) {
    return NULL;
}

UWidget* UUserInterfaceLibrary::FindFirstFocusableChild(UPanelWidget* Panel) {
    return NULL;
}


