#include "ActionBarWidget.h"
#include "ActionBarEntryWidget.h"
#include "ActionBarSubsystem.h"
#include "Components/PanelWidget.h"
#include "PieActionBar.h"

UActionBarWidget::UActionBarWidget() : UUserWidget(FObjectInitializer::Get()) {
    this->EntryWidgetClass = NULL;
    this->EntriesPanel = NULL;
}

void UActionBarWidget::SetEntries(const TArray<FActionBarEntryData>& Entries) {
    if (!PieActionBar::IsEnabled(GetOwningLocalPlayer())) return;

    CurrentEntries = Entries;
    if (GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(ThisClass, OnEntriesRefreshed))) {
        OnEntriesRefreshed(CurrentEntries);
        return;
    }
    if (!EntriesPanel || !EntryWidgetClass) return;

    EntriesPanel->ClearChildren();
    for (const FActionBarEntryData& EntryData : CurrentEntries) {
        if (UActionBarEntryWidget* Entry = CreateWidget<UActionBarEntryWidget>(this, EntryWidgetClass)) {
            Entry->SetEntryData(EntryData);
            EntriesPanel->AddChild(Entry);
        }
    }
}

void UActionBarWidget::RefreshFromSubsystem() {
    ULocalPlayer* Player = GetOwningLocalPlayer();
    if (!PieActionBar::IsEnabled(Player)) return;

    if (const UActionBarSubsystem* Bar = Player->GetSubsystem<UActionBarSubsystem>()) {
        SetEntries(Bar->GetCurrentEntries());
    }
}

void UActionBarWidget::HandleActionBarEntriesChanged(const TArray<FActionBarEntryData>& Entries) {
    SetEntries(Entries);
}

void UActionBarWidget::NativeConstruct()
{
    Super::NativeConstruct();
    ULocalPlayer* Player = GetOwningLocalPlayer();
    if (!PieActionBar::IsEnabled(Player)) return;

    if (UActionBarSubsystem* Bar = Player->GetSubsystem<UActionBarSubsystem>()) {
        Bar->OnActionBarEntriesChanged.AddUniqueDynamic(this, &ThisClass::HandleActionBarEntriesChanged);
        RefreshFromSubsystem();
    }
}

void UActionBarWidget::NativeDestruct()
{
    ULocalPlayer* Player = GetOwningLocalPlayer();
    if (PieActionBar::IsRequested() && Player) {
        if (UActionBarSubsystem* Bar = Player->GetSubsystem<UActionBarSubsystem>()) {
            Bar->OnActionBarEntriesChanged.RemoveDynamic(this, &ThisClass::HandleActionBarEntriesChanged);
        }
    }
    Super::NativeDestruct();
}


