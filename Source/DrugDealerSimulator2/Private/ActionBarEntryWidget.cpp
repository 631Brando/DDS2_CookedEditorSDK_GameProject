#include "ActionBarEntryWidget.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "InputGlyphWidget.h"
#include "PieActionBar.h"

UActionBarEntryWidget::UActionBarEntryWidget() : UUserWidget(FObjectInitializer::Get()) {
    this->GlyphWidgetClass = NULL;
    this->ActionNameText = NULL;
    this->GlyphsPanel = NULL;
}

void UActionBarEntryWidget::SetEntryData(const FActionBarEntryData& NewEntryData) {
    if (!PieActionBar::IsEnabled(GetOwningLocalPlayer())) return;

    EntryData = NewEntryData;
    if (GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(ThisClass, OnEntryDataAssigned))) {
        OnEntryDataAssigned(EntryData);
        return;
    }
    if (ActionNameText) ActionNameText->SetText(EntryData.DisplayName);
    if (!GlyphsPanel || !GlyphWidgetClass) return;

    GlyphsPanel->ClearChildren();
    for (const FActionBarGlyphData& Data : EntryData.Glyphs) {
        if (UInputGlyphWidget* Glyph = CreateWidget<UInputGlyphWidget>(this, GlyphWidgetClass)) {
            Glyph->SetGlyphData(Data);
            GlyphsPanel->AddChild(Glyph);
        }
    }
}

FActionBarEntryData UActionBarEntryWidget::GetEntryData() const {
    return PieActionBar::IsEnabled(GetOwningLocalPlayer()) ? EntryData : FActionBarEntryData();
}


