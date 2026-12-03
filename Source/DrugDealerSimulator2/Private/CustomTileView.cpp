#include "CustomTileView.h"
#include "PieActionBar.h"
#include "SCommonTileView.h"

namespace
{
template<typename ItemType>
class SPieColumnTileView : public SCommonTileView<ItemType>
{
public:
    void SetColumns(int32 InColumns)
    {
        if (Columns == 0)
        {
            // Capture the real stock width, including whichever spacing rule UMG selected.
            DefaultWidth = this->GetItemWidth();
        }
        Columns = InColumns;
        if (Columns > 0)
        {
            this->SetItemWidth(TAttribute<float>::Create(
                TAttribute<float>::FGetter::CreateSP(this, &SPieColumnTileView::GetColumnWidth)));
        }
        else
        {
            this->SetItemWidth(DefaultWidth);
        }
        this->RequestListRefresh();
    }

private:
    float GetColumnWidth() const
    {
        // Slate's last allotted panel width already accounts for the scrollbar.
        const double PanelWidth = this->PanelGeometryLastTick.GetLocalSize().X;
        if (Columns <= 0 || !FMath::IsFinite(PanelWidth) || PanelWidth < Columns)
        {
            return DefaultWidth;
        }
        // Keep FloorToInt(panel/tile) stable across the Slate float conversion.
        return static_cast<float>((PanelWidth - UE_KINDA_SMALL_NUMBER) / Columns);
    }

    int32 Columns = 0;
    float DefaultWidth = 0.f;
};
}

UCustomTileView::UCustomTileView(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->EntriesPerRow = 0;
    this->ScrollbarSize = 16.00f;
    this->DisabledScrollbarVisibility = ESlateVisibility::Hidden;
}

TSharedRef<STableViewBase> UCustomTileView::RebuildListWidget()
{
    bUsesPieColumns = PieActionBar::IsEnabled(GetOwningLocalPlayer()) && Orientation == Orient_Vertical;
    if (!bUsesPieColumns)
    {
        return Super::RebuildListWidget();
    }

    const TSharedRef<SPieColumnTileView<UObject*>> View = ConstructTileView<SPieColumnTileView>();
    View->SetColumns(EntriesPerRow);
    return View;
}

void UCustomTileView::SetEntriesPerRow(int32 InEntriesPerRow)
{
    if (!PieActionBar::IsEnabled(GetOwningLocalPlayer()) || Orientation != Orient_Vertical || InEntriesPerRow < 0)
    {
        return;
    }
    EntriesPerRow = InEntriesPerRow;
    if (bUsesPieColumns && MyTileView.IsValid())
    {
        StaticCastSharedPtr<SPieColumnTileView<UObject*>>(MyTileView)->SetColumns(EntriesPerRow);
    }
}


