#include "UserInterfaceLibrary.h"
#include "Templates/SubclassOf.h"

UUserInterfaceLibrary::UUserInterfaceLibrary() {
}

void UUserInterfaceLibrary::SuppressHoverTooltipsWhileMenuOpen(UMenuAnchor* Anchor) {
}

void UUserInterfaceLibrary::ShowFloatingTooltipWhileFocused(UWidget* Anchor, UWidget* Tooltip, const FUserInterfaceFocusVisualEvent& OnShown, const FUserInterfaceFocusVisualEvent& OnHidden, float Gap, int32 ZOrder, UWidget* PlaceBelow, UWidget* PlaceBeside) {
}

void UUserInterfaceLibrary::SetNavigationRulesCustomBoundary(UWidget* Widget, FCustomWidgetNavigationDelegate Delegate) {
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

UWidget* UUserInterfaceLibrary::FindShownWidgetWithInterface(UWidget* Root, TSubclassOf<UInterface> Interface) {
    return NULL;
}

UWidget* UUserInterfaceLibrary::FindPanelNavigationTarget(UWidget* Context, EUINavigation Direction, UWidget* OwnPanel, UWidget* LeftPanel, UWidget* RightPanel, UWidget* UpPanel, UWidget* DownPanel, UWidget* Otherwise) {
    return NULL;
}

int32 UUserInterfaceLibrary::FindNearestChildIndex(UPanelWidget* Panel, UWidget* Source, TEnumAsByte<EOrientation> Axis) {
    return 0;
}

UWidget* UUserInterfaceLibrary::FindFirstFocusableDescendant(UWidget* Root) {
    return NULL;
}


