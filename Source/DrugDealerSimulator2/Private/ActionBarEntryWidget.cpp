#include "ActionBarEntryWidget.h"

UActionBarEntryWidget::UActionBarEntryWidget() : UUserWidget(FObjectInitializer::Get()) {
    this->GlyphWidgetClass = NULL;
    this->ActionNameText = NULL;
    this->GlyphsPanel = NULL;
}

void UActionBarEntryWidget::SetEntryData(const FActionBarEntryData& NewEntryData) {
}


FActionBarEntryData UActionBarEntryWidget::GetEntryData() const {
    return FActionBarEntryData{};
}


