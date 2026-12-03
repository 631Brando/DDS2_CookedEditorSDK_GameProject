#include "CustomTileView.h"

UCustomTileView::UCustomTileView(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->EntriesPerRow = 0;
    this->ScrollbarSize = 16.00f;
    this->DisabledScrollbarVisibility = ESlateVisibility::Hidden;
}

void UCustomTileView::SetEntriesPerRow(int32 InEntriesPerRow) {
}


