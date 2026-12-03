#include "HeldItemPreviewSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "PieActionBar.h"

UHeldItemPreviewSubsystem::UHeldItemPreviewSubsystem() {
}

void UHeldItemPreviewSubsystem::SetHeldItemPreview(UUserWidget* TransferOwner, UUserWidget* DragVisual) {
    ULocalPlayer* Player = GetLocalPlayer();
    if (!PieActionBar::IsEnabled(Player) || !IsValid(TransferOwner) || !IsValid(DragVisual) ||
        TransferOwner == DragVisual || TransferOwner->GetOwningLocalPlayer() != Player ||
        DragVisual->GetOwningLocalPlayer() != Player)
    {
        return;
    }
    if (PreviewOwner == TransferOwner && Preview == DragVisual)
    {
        return;
    }
    if (DragVisual->GetParent() || (DragVisual->IsInViewport() && Preview != DragVisual))
    {
        return;
    }

    ReleasePreview();
    if (!DragVisual->AddToPlayerScreen(100))
    {
        return;
    }
    OriginalVisibility = DragVisual->GetVisibility();
    DragVisual->SetVisibility(ESlateVisibility::HitTestInvisible);
    PreviewOwner = TransferOwner;
    Preview = DragVisual;
    PreviewTick = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &UHeldItemPreviewSubsystem::UpdatePreview));
}

void UHeldItemPreviewSubsystem::ClearHeldItemPreview(UUserWidget* TransferOwner) {
    if (TransferOwner && PreviewOwner == TransferOwner)
    {
        ReleasePreview();
    }
}

void UHeldItemPreviewSubsystem::Deinitialize()
{
    ReleasePreview();
    Super::Deinitialize();
}

void UHeldItemPreviewSubsystem::ReleasePreview()
{
    if (PreviewTick.IsValid())
    {
        FTSTicker::RemoveTicker(PreviewTick);
        PreviewTick.Reset();
    }
    UUserWidget* Visual = Preview.Get();
    Preview.Reset();
    PreviewOwner.Reset();
    if (Visual)
    {
        Visual->RemoveFromParent();
        Visual->SetVisibility(OriginalVisibility);
    }
}

bool UHeldItemPreviewSubsystem::UpdatePreview(float DeltaTime)
{
    ULocalPlayer* Player = GetLocalPlayer();
    const UUserWidget* Owner = PreviewOwner.Get();
    UUserWidget* Visual = Preview.Get();
    APlayerController* Controller = Player ? Player->GetPlayerController(Player->GetWorld()) : nullptr;
    if (!Owner || !Owner->IsVisible() || !Visual || !Visual->IsInViewport() ||
        !Controller || !PieActionBar::IsEnabled(Player) || !FSlateApplication::IsInitialized())
    {
        PreviewTick.Reset();
        ReleasePreview();
        return false;
    }

    const FGeometry PlayerScreen = UWidgetLayoutLibrary::GetPlayerScreenWidgetGeometry(Controller);
    Visual->SetPositionInViewport(PlayerScreen.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos()), false);
    return true;
}


