#include "UserInterfaceLibrary.h"
#include "ActionBarInputDeviceManager.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Button.h"
#include "Components/MenuAnchor.h"
#include "Components/PanelWidget.h"
#include "Containers/Ticker.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Layout/WidgetPath.h"
#include "PieActionBar.h"
#include "Widgets/Input/SButton.h"

namespace
{
ULocalPlayer* GetPiePlayer(const UObject* Context)
{
    if (!PieActionBar::IsRequested() || !Context) return nullptr;

    ULocalPlayer* Player = nullptr;
    if (const UWidget* Widget = Cast<UWidget>(Context)) {
        Player = Widget->GetOwningLocalPlayer();
    } else if (const APlayerController* Controller = Cast<APlayerController>(Context)) {
        Player = Controller->GetLocalPlayer();
    }
    if (!Player) {
        UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(Context, EGetWorldErrorMode::ReturnNull) : nullptr;
        Player = World ? World->GetFirstLocalPlayerFromController() : nullptr;
    }
    return PieActionBar::IsEnabled(Player) ? Player : nullptr;
}

bool IsShownAndEnabled(const UWidget* Widget)
{
    return Widget && Widget->IsRendered() && Widget->GetIsEnabled();
}

bool HasShownSlatePath(const UWidget* Widget)
{
    if (!IsShownAndEnabled(Widget) || !FSlateApplication::IsInitialized()) return false;

    const TSharedPtr<SWidget> SlateWidget = Widget->GetCachedWidget();
    FWidgetPath Path;
    if (!SlateWidget || !FSlateApplication::Get().GeneratePathToWidgetUnchecked(SlateWidget.ToSharedRef(), Path)) {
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

bool SupportsFocus(const UWidget& Widget)
{
    const TSharedPtr<SWidget> SlateWidget = Widget.GetCachedWidget();
    return SlateWidget && SlateWidget->SupportsKeyboardFocus();
}

bool VisitShownTree(UWidget* Root, TFunctionRef<bool(UWidget&)> Visit, bool bIncludeRoot = true)
{
    if (!IsShownAndEnabled(Root)) return false;
    if (bIncludeRoot && Visit(*Root)) return true;

    if (const UUserWidget* UserWidget = Cast<UUserWidget>(Root)) {
        return VisitShownTree(UserWidget->GetRootWidget(), Visit);
    }
    if (const UPanelWidget* Panel = Cast<UPanelWidget>(Root)) {
        for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index) {
            if (VisitShownTree(Panel->GetChildAt(Index), Visit)) return true;
        }
    }
    return false;
}

UWidget* FindInShownTree(UWidget* Root, TFunctionRef<bool(const UWidget&)> Matches, bool bIncludeRoot = true)
{
    UWidget* Match = nullptr;
    VisitShownTree(Root, [&Matches, &Match](UWidget& Widget) {
        if (!Matches(Widget)) return false;

        Match = &Widget;
        return true;
    }, bIncludeRoot);
    return Match;
}

bool WidgetHasFocus(const UWidget* Widget, APlayerController* Controller)
{
    return Controller && IsShownAndEnabled(Widget) &&
        (Widget->HasUserFocus(Controller) || Widget->HasUserFocusedDescendants(Controller));
}

bool TryFocus(UWidget* Widget, APlayerController* Controller)
{
    if (!Controller || !HasShownSlatePath(Widget)) return false;

    UWidget* Target = FindInShownTree(Widget, SupportsFocus);
    if (!Target) return false;

    Target->SetUserFocus(Controller);
    return WidgetHasFocus(Target, Controller);
}

TOptional<FVector2f> GetNavigationCenter(const SWidget& Widget)
{
    const FSlateRect Bounds = Widget.GetPaintSpaceGeometry().GetRenderBoundingRect();
    const FVector2f Size = Bounds.GetSize2f();
    const FVector2f Center = Bounds.GetCenter2f();
    if (Size.ContainsNaN() || Size.X <= 0.f || Size.Y <= 0.f || Center.ContainsNaN()) return {};

    return Center;
}

TOptional<FVector2f> GetNavigationSource(const UWidget& Context, const ULocalPlayer& Player)
{
    APlayerController* Controller = Player.GetPlayerController(Player.GetWorld());
    if (WidgetHasFocus(&Context, Controller)) {
        const TSharedPtr<const FSlateUser> SlateUser = Player.GetSlateUser();
        const TSharedPtr<SWidget> Focused = SlateUser ? SlateUser->GetFocusedWidget() : nullptr;
        if (Focused) {
            if (TOptional<FVector2f> Center = GetNavigationCenter(*Focused)) return Center;
        }
    }
    return GetNavigationCenter(*Context.GetCachedWidget());
}

FVector2f GetNavigationDirection(EUINavigation Direction)
{
    switch (Direction) {
        case EUINavigation::Left:  return FVector2f(-1.f, 0.f);
        case EUINavigation::Right: return FVector2f(1.f, 0.f);
        case EUINavigation::Up:    return FVector2f(0.f, -1.f);
        case EUINavigation::Down:  return FVector2f(0.f, 1.f);
        default:                   return FVector2f::ZeroVector;
    }
}

UWidget* FindDirectionalTarget(UWidget* Panel, ULocalPlayer* Player, const TOptional<FVector2f>& Source,
    const FVector2f& Direction)
{
    if (!Source || Direction.IsZero() || GetPiePlayer(Panel) != Player || !HasShownSlatePath(Panel)) {
        return nullptr;
    }

    UWidget* Nearest = nullptr;
    float NearestSquared = TNumericLimits<float>::Max();
    VisitShownTree(Panel, [&](UWidget& Widget) {
        if (!SupportsFocus(Widget)) return false;
        const TOptional<FVector2f> Center = GetNavigationCenter(*Widget.GetCachedWidget());
        if (!Center) return false;

        const FVector2f Offset = *Center - *Source;
        const float DistanceSquared = Offset.SizeSquared();
        if (FVector2f::DotProduct(Direction, Offset) > UE_KINDA_SMALL_NUMBER && DistanceSquared < NearestSquared) {
            Nearest = &Widget;
            NearestSquared = DistanceSquared;
        }
        return false;
    });
    return Nearest;
}

struct FFocusTooltip
{
    TWeakObjectPtr<UWidget> Anchor;
    TWeakObjectPtr<UWidget> Tooltip;
    TWeakObjectPtr<UWidget> Below;
    TWeakObjectPtr<UWidget> Beside;
    TWeakObjectPtr<UWidget> Above;
    FUserInterfaceFocusVisualEvent Shown;
    FUserInterfaceFocusVisualEvent Hidden;
    FTSTicker::FDelegateHandle Tick;
    float Gap = 0.0f;
    int32 ZOrder = 0;
    ESlateVisibility OriginalVisibility = ESlateVisibility::Visible;
    bool bShown = false;

    void Hide()
    {
        if (!bShown) return;
        bShown = false;
        if (UWidget* Widget = Tooltip.Get())
        {
            Widget->RemoveFromParent();
            Widget->SetVisibility(OriginalVisibility);
        }
        Hidden.ExecuteIfBound();
    }

    bool Update()
    {
        UWidget* Target = Anchor.Get();
        UWidget* Visual = Tooltip.Get();
        ULocalPlayer* Player = GetPiePlayer(Target);
        APlayerController* Controller = Player ? Player->GetPlayerController(Player->GetWorld()) : nullptr;
        UGameViewportSubsystem* Viewport = Controller ? UGameViewportSubsystem::Get(Controller->GetWorld()) : nullptr;
        if (!Visual || !Viewport)
        {
            Hide();
            return false;
        }
        if (!HasShownSlatePath(Target) || !WidgetHasFocus(Target, Controller))
        {
            Hide();
            return true;
        }

        const FGeometry Screen = UWidgetLayoutLibrary::GetPlayerScreenWidgetGeometry(Controller);
        const auto PositionAt = [&Screen](const UWidget& Widget, FVector2D Alignment)
        {
            const auto& Geometry = Widget.GetCachedGeometry();
            return Screen.AbsoluteToLocal(Geometry.LocalToAbsolute(Geometry.GetLocalSize() * Alignment));
        };
        const auto Reference = [Target](const TWeakObjectPtr<UWidget>& Candidate) -> UWidget&
        {
            UWidget* Widget = Candidate.Get();
            return HasShownSlatePath(Widget) && Widget->GetOwningLocalPlayer() == Target->GetOwningLocalPlayer()
                ? *Widget : *Target;
        };
        const FVector2D BelowEdge = PositionAt(Reference(Below), FVector2D(0, 1));
        const FVector2D RightEdge = PositionAt(Reference(Beside), FVector2D(Beside.IsValid() ? 1 : 0, 0));
        const FVector2D AboveEdge = PositionAt(Reference(Above), FVector2D(0, 0));
        const FVector2D ScreenSize = Screen.GetLocalSize();
        Visual->ForceLayoutPrepass();
        const FVector2D Size = Visual->GetDesiredSize();
        const double Top = BelowEdge.Y + Gap;
        const double X = RightEdge.X + (Beside.IsValid() ? Gap : 0.0f);
        const double Y = Top + Size.Y <= ScreenSize.Y ? Top : AboveEdge.Y - Gap - Size.Y;
        const FVector2D Position(FMath::Clamp(X, 0.0, FMath::Max(0.0, ScreenSize.X - Size.X)),
            FMath::Clamp(Y, 0.0, FMath::Max(0.0, ScreenSize.Y - Size.Y)));
        FGameViewportWidgetSlot Slot;
        Slot.ZOrder = ZOrder;
        Slot = UGameViewportSubsystem::SetWidgetSlotPosition(Slot, Visual, Position, false);
        if (bShown)
        {
            Viewport->SetWidgetSlot(Visual, Slot);
        }
        else if (!Visual->GetParent() && !Viewport->IsWidgetAdded(Visual) && Viewport->AddWidgetForPlayer(Visual, Player, Slot))
        {
            OriginalVisibility = Visual->GetVisibility();
            Visual->SetVisibility(ESlateVisibility::HitTestInvisible);
            bShown = true;
            Shown.ExecuteIfBound();
        }
        return true;
    }
};

TMap<TWeakObjectPtr<const UWidget>, TSharedPtr<FFocusTooltip>> FocusTooltips;

TSet<TWeakObjectPtr<UMenuAnchor>> SuppressingMenus;
FTSTicker::FDelegateHandle MenuTooltipTick;
bool bPreviousAllowTooltips = true;
bool bHoverTooltipsSuppressed = false;

void SetMenuHoverSuppression(bool bMenuOpen)
{
    if (bMenuOpen == bHoverTooltipsSuppressed || !FSlateApplication::IsInitialized()) return;
    auto& Slate = FSlateApplication::Get();
    if (bMenuOpen)
    {
        bPreviousAllowTooltips = Slate.GetAllowTooltips();
        Slate.CloseToolTip();
    }
    Slate.SetAllowTooltips(!bMenuOpen && bPreviousAllowTooltips);
    bHoverTooltipsSuppressed = bMenuOpen;
}
}

UUserInterfaceLibrary::UUserInterfaceLibrary() {
}

void UUserInterfaceLibrary::SuppressHoverTooltipsWhileMenuOpen(UMenuAnchor* Anchor) {
    if (!GetPiePlayer(Anchor) || !FSlateApplication::IsInitialized()) return;
    SuppressingMenus.Add(Anchor);
    if (Anchor->IsOpen()) SetMenuHoverSuppression(true);
    if (MenuTooltipTick.IsValid()) return;
    MenuTooltipTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
    {
        bool bMenuOpen = false;
        for (auto It = SuppressingMenus.CreateIterator(); It; ++It)
        {
            const UMenuAnchor* Menu = It->Get();
            if (!Menu || !GetPiePlayer(Menu) || !HasShownSlatePath(Menu))
            {
                It.RemoveCurrent();
                continue;
            }
            bMenuOpen |= Menu->IsOpen();
        }
        SetMenuHoverSuppression(bMenuOpen);
        if (!SuppressingMenus.IsEmpty()) return true;
        MenuTooltipTick.Reset();
        return false;
    }));
}

void UUserInterfaceLibrary::ShowFloatingTooltipWhileFocused(UWidget* Anchor, UWidget* Tooltip, const FUserInterfaceFocusVisualEvent& OnShown, const FUserInterfaceFocusVisualEvent& OnHidden, float Gap, int32 ZOrder, UWidget* PlaceBelow, UWidget* PlaceBeside, UWidget* KeepAbove) {
    ULocalPlayer* Player = GetPiePlayer(Anchor);
    if (!Player || !Tooltip || Anchor == Tooltip || Tooltip->GetWorld() != Anchor->GetWorld() ||
        Tooltip->GetParent() || !FMath::IsFinite(Gap))
    {
        return;
    }
    HideFloatingTooltip(Anchor);
    const TWeakObjectPtr<const UWidget> Key(Anchor);
    auto State = MakeShared<FFocusTooltip>();
    State->Anchor = Anchor;
    State->Tooltip = Tooltip;
    State->Below = PlaceBelow;
    State->Beside = PlaceBeside;
    State->Above = KeepAbove;
    State->Shown = OnShown;
    State->Hidden = OnHidden;
    State->Gap = FMath::Max(0.f, Gap);
    State->ZOrder = ZOrder;
    FocusTooltips.Add(Key, State);
    State->Tick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Key, State](float)
    {
        if (State->Update()) return true;
        if (FocusTooltips.FindRef(Key) == State) FocusTooltips.Remove(Key);
        return false;
    }));
}

void UUserInterfaceLibrary::SetNavigationRulesCustomBoundary(UWidget* Widget, FCustomWidgetNavigationDelegate Delegate) {
    if (!GetPiePlayer(Widget) || !Delegate.IsBound()) return;

    for (EUINavigation Direction : {EUINavigation::Left, EUINavigation::Right, EUINavigation::Up, EUINavigation::Down}) {
        Widget->SetNavigationRuleCustomBoundary(Direction, Delegate);
    }
}

void UUserInterfaceLibrary::ReleasePlayerInputKey(APlayerController* PlayerController, FKey Key) {
    const ULocalPlayer* Player = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
    if (!PieActionBar::IsEnabled(Player) || !Key.IsValid() || !PlayerController->IsInputKeyDown(Key)) return;

    const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetPrimaryInputDeviceForUser(Player->GetPlatformUserId());
    PlayerController->InputKey(FInputKeyParams(Key, IE_Released, 0.0, Key.IsGamepadKey(), Device));
}

bool UUserInterfaceLibrary::PressButtonOnGamepadKey(const FKeyEvent& KeyEvent, FKey Key, UButton* Button) {
    if (!Key.IsGamepadKey() || KeyEvent.GetKey() != Key || KeyEvent.IsRepeat()) return false;

    const ULocalPlayer* Player = GetPiePlayer(Button);
    const TSharedPtr<const FSlateUser> SlateUser = Player ? Player->GetSlateUser() : nullptr;
    return SlateUser && KeyEvent.GetUserIndex() == static_cast<uint32>(SlateUser->GetUserIndex()) &&
        PressButtonIfAvailable(Button);
}

bool UUserInterfaceLibrary::PressButtonIfAvailable(UButton* Button) {
#if WITH_EDITOR && !UE_BUILD_SHIPPING
    if (!GetPiePlayer(Button) || !HasShownSlatePath(Button) || Button->IsPressed()) return false;

    const TSharedPtr<SWidget> SlateWidget = Button->GetCachedWidget();
    static const FName SlateButtonType(TEXT("SButton"));
    if (!SlateWidget || SlateWidget->GetType() != SlateButtonType) return false;

    StaticCastSharedPtr<SButton>(SlateWidget)->SimulateClick();
    return true;
#else
    return false;
#endif
}

bool UUserInterfaceLibrary::IsUsingGamepad(const UWidget* Widget) {
    const ULocalPlayer* Player = GetPiePlayer(Widget);
    const UActionBarInputDeviceManager* Devices = Player ? Player->GetSubsystem<UActionBarInputDeviceManager>() : nullptr;
    return Devices && Devices->GetCurrentInputDeviceType() != EActionBarInputDeviceType::KeyboardMouse;
}

bool UUserInterfaceLibrary::IsInsideUserWidgetOfClass(const UWidget* Widget, TSubclassOf<UUserWidget> WidgetClass) {
    if (!WidgetClass || !GetPiePlayer(Widget)) return false;

    for (const UUserWidget* Owner = GetOwningUserWidget(Widget); Owner; Owner = GetOwningUserWidget(Owner)) {
        if (Owner->IsA(WidgetClass)) return true;
    }
    return false;
}

bool UUserInterfaceLibrary::IsAnyKeyHeldForAction(APlayerController* PlayerController, const UInputAction* Action, bool bGamepadOnly) {
    const ULocalPlayer* Player = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
    if (!Action || !PieActionBar::IsEnabled(Player)) return false;

    const UEnhancedInputLocalPlayerSubsystem* Input = Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
    if (!Input) return false;

    return Input->QueryKeysMappedToAction(Action).ContainsByPredicate([PlayerController, bGamepadOnly](const FKey& Key) {
        return Key.IsValid() && (!bGamepadOnly || Key.IsGamepadKey()) && PlayerController->IsInputKeyDown(Key);
    });
}

void UUserInterfaceLibrary::HideFloatingTooltip(const UWidget* Anchor) {
    TSharedPtr<FFocusTooltip> State;
    if (Anchor && FocusTooltips.RemoveAndCopyValue(TWeakObjectPtr<const UWidget>(Anchor), State))
    {
        FTSTicker::RemoveTicker(State->Tick);
        State->Hide();
    }
}

bool UUserInterfaceLibrary::HasFocusWithin(const UWidget* Widget) {
    const ULocalPlayer* Player = GetPiePlayer(Widget);
    return Player && WidgetHasFocus(Widget, Player->GetPlayerController(Player->GetWorld()));
}

UUserWidget* UUserInterfaceLibrary::GetOwningUserWidget(const UWidget* Widget) {
    if (!GetPiePlayer(Widget)) return nullptr;

    for (const UWidget* Current = Widget; Current; Current = Current->GetParent()) {
        if (Current != Widget) {
            if (const UUserWidget* Parent = Cast<UUserWidget>(Current)) return const_cast<UUserWidget*>(Parent);
        }
        if (UUserWidget* Owner = Current->GetTypedOuter<UUserWidget>()) return Owner;
    }
    return nullptr;
}

bool UUserInterfaceLibrary::FocusShownWidgetOfClass(const UObject* WorldContext, TSubclassOf<UUserWidget> WidgetClass) {
    ULocalPlayer* Player = GetPiePlayer(WorldContext);
    if (!Player || !WidgetClass) return false;

    APlayerController* Controller = Player->GetPlayerController(Player->GetWorld());
    TArray<UUserWidget*> Widgets;
    UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Player, Widgets, WidgetClass, false);
    for (UUserWidget* Widget : Widgets) {
        if (Widget && Widget->GetOwningLocalPlayer() == Player && TryFocus(Widget, Controller)) {
            return true;
        }
    }
    return false;
}

bool UUserInterfaceLibrary::FocusChildAt(UPanelWidget* Panel, int32 ChildIndex) {
    const ULocalPlayer* Player = GetPiePlayer(Panel);
    return Player && TryFocus(Panel->GetChildAt(ChildIndex), Player->GetPlayerController(Player->GetWorld()));
}

UWidget* UUserInterfaceLibrary::FindShownWidgetWithInterface(UWidget* Root, TSubclassOf<UInterface> Interface) {
    if (!Interface || !GetPiePlayer(Root) || !HasShownSlatePath(Root)) return nullptr;

    return FindInShownTree(Root, [Interface](const UWidget& Widget) {
        return Widget.GetClass()->ImplementsInterface(Interface);
    });
}

UWidget* UUserInterfaceLibrary::FindPanelNavigationTarget(UWidget* Context, EUINavigation Direction, UWidget* OwnPanel, UWidget* LeftPanel, UWidget* RightPanel, UWidget* UpPanel, UWidget* DownPanel, UWidget* Otherwise) {
    UWidget* AdjacentPanel = nullptr;
    switch (Direction) {
        case EUINavigation::Left:  AdjacentPanel = LeftPanel; break;
        case EUINavigation::Right: AdjacentPanel = RightPanel; break;
        case EUINavigation::Up:    AdjacentPanel = UpPanel; break;
        case EUINavigation::Down:  AdjacentPanel = DownPanel; break;
        default: break;
    }
    return FindNavigationTargetInPanels(Context, Direction, OwnPanel, AdjacentPanel, Otherwise);
}

int32 UUserInterfaceLibrary::FindNearestChildIndex(UPanelWidget* Panel, UWidget* Source, TEnumAsByte<EOrientation> Axis) {
    ULocalPlayer* Player = GetPiePlayer(Panel);
    if (!Player) return 0;
    if (GetPiePlayer(Source) != Player || !HasShownSlatePath(Panel) || !HasShownSlatePath(Source) ||
        (Axis != Orient_Horizontal && Axis != Orient_Vertical)) {
        return INDEX_NONE;
    }

    const TOptional<FVector2f> SourceCenter = GetNavigationCenter(*Source->GetCachedWidget());
    if (!SourceCenter) return INDEX_NONE;

    int32 NearestIndex = INDEX_NONE;
    float NearestDistance = TNumericLimits<float>::Max();
    for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index) {
        UWidget* Child = Panel->GetChildAt(Index);
        if (!FindInShownTree(Child, SupportsFocus)) continue;
        const TOptional<FVector2f> Center = GetNavigationCenter(*Child->GetCachedWidget());
        if (!Center) continue;

        const FVector2f Delta = *Center - *SourceCenter;
        const float Distance = FMath::Abs(Axis == Orient_Horizontal ? Delta.X : Delta.Y);
        if (Distance < NearestDistance) {
            NearestIndex = Index;
            NearestDistance = Distance;
        }
    }
    return NearestIndex;
}

UWidget* UUserInterfaceLibrary::FindNavigationTargetInPanels(UWidget* Context, EUINavigation Direction, UWidget* FirstPanel, UWidget* SecondPanel, UWidget* Otherwise) {
    ULocalPlayer* Player = GetPiePlayer(Context);
    if (!Player || !HasShownSlatePath(Context)) return nullptr;

    const TOptional<FVector2f> Source = GetNavigationSource(*Context, *Player);
    const FVector2f Offset = GetNavigationDirection(Direction);
    if (UWidget* Target = FindDirectionalTarget(FirstPanel, Player, Source, Offset)) return Target;
    if (SecondPanel != FirstPanel) {
        if (UWidget* Target = FindDirectionalTarget(SecondPanel, Player, Source, Offset)) return Target;
    }
    return GetPiePlayer(Otherwise) == Player && HasShownSlatePath(Otherwise)
        ? FindInShownTree(Otherwise, SupportsFocus) : nullptr;
}

int32 UUserInterfaceLibrary::FindFocusedChildIndex(UPanelWidget* Panel) {
    const ULocalPlayer* Player = GetPiePlayer(Panel);
    if (!Player) return 0;

    APlayerController* Controller = Player->GetPlayerController(Player->GetWorld());
    for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index) {
        if (WidgetHasFocus(Panel->GetChildAt(Index), Controller)) return Index;
    }
    return INDEX_NONE;
}

UWidget* UUserInterfaceLibrary::FindFirstFocusableDescendant(UWidget* Root) {
    if (!GetPiePlayer(Root) || !HasShownSlatePath(Root)) return nullptr;

    return FindInShownTree(Root, SupportsFocus, false);
}

UWidget* UUserInterfaceLibrary::FindFirstFocusableChild(UPanelWidget* Panel) {
    if (!GetPiePlayer(Panel) || !HasShownSlatePath(Panel)) return nullptr;

    for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index) {
        UWidget* Child = Panel->GetChildAt(Index);
        if (IsShownAndEnabled(Child) && SupportsFocus(*Child)) return Child;
    }
    return nullptr;
}


