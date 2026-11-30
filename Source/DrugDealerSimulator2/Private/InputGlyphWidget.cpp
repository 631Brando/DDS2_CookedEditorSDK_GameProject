#include "InputGlyphWidget.h"

UInputGlyphWidget::UInputGlyphWidget() : UUserWidget(FObjectInitializer::Get()) {
    this->GlyphImage = NULL;
    this->GlyphText = NULL;
}

void UInputGlyphWidget::SetGlyphData(const FActionBarGlyphData& NewGlyphData) {
}


FActionBarGlyphData UInputGlyphWidget::GetGlyphData() const {
    return FActionBarGlyphData{};
}


