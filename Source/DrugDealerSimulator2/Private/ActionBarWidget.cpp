#include "ActionBarWidget.h"

UActionBarWidget::UActionBarWidget() : UUserWidget(FObjectInitializer::Get()) {
    this->EntryWidgetClass = NULL;
    this->EntriesPanel = NULL;
}

void UActionBarWidget::SetEntries(const TArray<FActionBarEntryData>& Entries) {
}

void UActionBarWidget::RefreshFromSubsystem() {
}


void UActionBarWidget::HandleActionBarEntriesChanged(const TArray<FActionBarEntryData>& Entries) {
}


