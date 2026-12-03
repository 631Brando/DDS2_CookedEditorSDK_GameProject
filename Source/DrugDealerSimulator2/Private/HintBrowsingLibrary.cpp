#include "HintBrowsingLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Layout/WidgetPath.h"
#include "PieActionBar.h"
#include "UserInterfaceLibrary.h"

namespace
{
struct FHintBrowsingState
{
    TWeakObjectPtr<UUserWidget> Root;
    TWeakObjectPtr<ULocalPlayer> Player;
    TWeakPtr<SWidget> PreviousFocus;
};

FHintBrowsingState BrowsingState;

bool IsShownWithin(const TSharedPtr<SWidget>& Widget, const SWidget* Root)
{
    if (!Widget || !FSlateApplication::IsInitialized()) return false;

    FWidgetPath Path;
    if (!FSlateApplication::Get().GeneratePathToWidgetUnchecked(Widget.ToSharedRef(), Path) ||
        (Root && !Path.ContainsWidget(Root))) {
        return false;
    }
    for (int32 Index = 0; Index < Path.Widgets.Num(); ++Index) {
        const SWidget& Ancestor = Path.Widgets[Index].Widget.Get();
        if (!Ancestor.GetVisibility().IsVisible() || !Ancestor.IsEnabled() || Ancestor.GetRenderOpacity() <= 0.f) {
            return false;
        }
    }
    return true;
}

TSharedPtr<SWidget> FindHintInTree(const UWidgetTree* Tree, UClass* HintClass, const SWidget& Root,
    TSet<const UWidgetTree*>& Visited)
{
    if (!Tree || Visited.Contains(Tree)) return nullptr;
    Visited.Add(Tree);

    TSharedPtr<SWidget> Found;
    Tree->ForEachWidget([&](UWidget* Candidate) {
        UUserWidget* Hint = Cast<UUserWidget>(Candidate);
        if (Found || !Hint || !Hint->IsRendered() || !Hint->GetIsEnabled()) return;

        if (Hint->IsA(HintClass)) {
            const TSharedPtr<SWidget> SlateHint = Hint->GetCachedWidget();
            if (SlateHint && SlateHint->SupportsKeyboardFocus() && IsShownWithin(SlateHint, &Root)) {
                Found = SlateHint;
                return;
            }
            if (UWidget* Focusable = UUserInterfaceLibrary::FindFirstFocusableDescendant(Hint)) {
                const TSharedPtr<SWidget> SlateChild = Focusable->GetCachedWidget();
                if (IsShownWithin(SlateChild, &Root)) {
                    Found = SlateChild;
                    return;
                }
            }
        }
        Found = FindHintInTree(Hint->WidgetTree, HintClass, Root, Visited);
    });
    return Found;
}

TSharedPtr<SWidget> FindHintFocus(UUserWidget* Root, UClass* HintClass)
{
    if (!HintClass || !Root || !PieActionBar::IsEnabled(Root->GetOwningLocalPlayer())) return nullptr;

    const TSharedPtr<SWidget> SlateRoot = Root->GetCachedWidget();
    if (!IsShownWithin(SlateRoot, nullptr)) return nullptr;

    TSet<const UWidgetTree*> Visited;
    return FindHintInTree(Root->WidgetTree, HintClass, *SlateRoot, Visited);
}
}

UHintBrowsingLibrary::UHintBrowsingLibrary() {
}

void UHintBrowsingLibrary::StopBrowsingHints(bool bRestoreFocus) {
    const FHintBrowsingState Previous = BrowsingState;
    BrowsingState = {};

    UUserWidget* Root = Previous.Root.Get();
    ULocalPlayer* Player = Previous.Player.Get();
    if (!bRestoreFocus || !Root || !PieActionBar::IsEnabled(Player)) return;

    const TSharedPtr<SWidget> SlateRoot = Root->GetCachedWidget();
    const TSharedPtr<SWidget> Focus = Previous.PreviousFocus.Pin();
    const TSharedPtr<FSlateUser> SlateUser = Player->GetSlateUser();
    if (!SlateRoot || !SlateUser || !Focus || !Focus->SupportsKeyboardFocus() ||
        !IsShownWithin(Focus, SlateRoot.Get())) {
        return;
    }

    const TSharedPtr<SWidget> Current = SlateUser->GetFocusedWidget();
    if (!Current || IsShownWithin(Current, SlateRoot.Get())) {
        FSlateApplication::Get().SetUserFocus(SlateUser->GetUserIndex(), Focus, EFocusCause::Navigation);
    }
}

void UHintBrowsingLibrary::ShowWhileHintsToBrowse(UWidget* Prompt, UUserWidget* Root, TSubclassOf<UUserWidget> HintClass) {
    ULocalPlayer* Player = Root ? Root->GetOwningLocalPlayer() : nullptr;
    if (!Prompt || !PieActionBar::IsEnabled(Player) || Prompt->GetOwningLocalPlayer() != Player) return;

    const bool bShow = HasHintsToBrowse(Root, HintClass);
    if (Prompt->IsVisible() != bShow) {
        Prompt->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }
}

bool UHintBrowsingLibrary::IsBrowsingHints() {
    const UUserWidget* Root = BrowsingState.Root.Get();
    return Root && PieActionBar::IsEnabled(BrowsingState.Player.Get()) &&
        IsShownWithin(Root->GetCachedWidget(), nullptr);
}

bool UHintBrowsingLibrary::HasHintsToBrowse(UUserWidget* Root, TSubclassOf<UUserWidget> HintClass) {
    return FindHintFocus(Root, HintClass).IsValid();
}

bool UHintBrowsingLibrary::HandleHintBrowsingKey(UUserWidget* Root, const FKeyEvent& KeyEvent, TSubclassOf<UUserWidget> HintClass) {
    if (KeyEvent.GetKey() != EKeys::Gamepad_RightThumbstick || !Root) return false;

    ULocalPlayer* Player = Root->GetOwningLocalPlayer();
    if (!PieActionBar::IsEnabled(Player)) return false;

    const TSharedPtr<FSlateUser> SlateUser = Player->GetSlateUser();
    if (!SlateUser || KeyEvent.GetUserIndex() != static_cast<uint32>(SlateUser->GetUserIndex())) return false;

    if (BrowsingState.Root.Get() == Root && IsBrowsingHints()) return true;
    if (KeyEvent.IsRepeat()) return false;

    const TSharedPtr<SWidget> Target = FindHintFocus(Root, HintClass);
    if (!Target) return false;

    BrowsingState.Root = Root;
    BrowsingState.Player = Player;
    BrowsingState.PreviousFocus = SlateUser->GetFocusedWidget();
    if (FSlateApplication::Get().SetUserFocus(SlateUser->GetUserIndex(), Target, EFocusCause::Navigation)) return true;

    BrowsingState = {};
    return false;
}


