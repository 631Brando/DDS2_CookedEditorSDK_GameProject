#include "DdsNavigationButton.h"
#include "PieActionBar.h"
#include "Widgets/Input/SButton.h"

namespace
{
// Slate exposes this mutator to subclasses. A member pointer updates the
// existing SButton without replacing its element in the active widget tree.
struct FSlateButtonFocusAccess : SButton
{
    static void Set(SButton& Button, bool bFocusable)
    {
        (Button.*(&FSlateButtonFocusAccess::SetIsFocusable))(bFocusable);
    }
};
}

UDdsNavigationButton::UDdsNavigationButton() {
}

void UDdsNavigationButton::SetNavigationFocusable(bool bFocusable) {
    if (PieActionBar::IsEnabled(GetOwningLocalPlayer()))
    {
        InitIsFocusable(bFocusable);
        if (MyButton.IsValid())
        {
            FSlateButtonFocusAccess::Set(*MyButton, bFocusable);
        }
    }
}


