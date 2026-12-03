#include "InputGlyphWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "PieActionBar.h"

UInputGlyphWidget::UInputGlyphWidget() : UUserWidget(FObjectInitializer::Get()) {
    this->GlyphImage = NULL;
    this->GlyphText = NULL;
}

void UInputGlyphWidget::SetGlyphData(const FActionBarGlyphData& NewGlyphData) {
    if (!PieActionBar::IsEnabled(GetOwningLocalPlayer())) return;

    GlyphData = NewGlyphData;
    if (GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(ThisClass, OnGlyphDataAssigned))) {
        OnGlyphDataAssigned(GlyphData);
        return;
    }
    const bool bShowTexture = GlyphData.Texture && !GlyphData.bIsTextOnly;
    if (GlyphImage) {
        GlyphImage->SetBrush(GlyphData.Brush);
        GlyphImage->SetVisibility(bShowTexture ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (GlyphText) {
        GlyphText->SetText(GlyphData.DisplayText);
        GlyphText->SetVisibility(bShowTexture ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    }
}

FActionBarGlyphData UInputGlyphWidget::GetGlyphData() const {
    return PieActionBar::IsEnabled(GetOwningLocalPlayer()) ? GlyphData : FActionBarGlyphData();
}


