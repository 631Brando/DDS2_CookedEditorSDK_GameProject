#pragma once
#include "CoreMinimal.h"
#include "CommonTileView.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonUI -ObjectName=CommonTileView -FallbackName=CommonTileView
#include "Layout/Margin.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=SlateCore -ObjectName=Margin -FallbackName=Margin
#include "Components/SlateWrapperTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=UMG -ObjectName=ESlateVisibility -FallbackName=ESlateVisibility
#include "CustomTileView.generated.h"

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UCustomTileView : public UCommonTileView {
    GENERATED_BODY()
public:
protected:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    int32 EntriesPerRow;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    float ScrollbarSize;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FMargin ScrollbarPadding;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FMargin ScrollbarSlotPadding;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    ESlateVisibility DisabledScrollbarVisibility;
    
public:
    UCustomTileView(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable)
    void SetEntriesPerRow(int32 InEntriesPerRow);

protected:
    virtual TSharedRef<STableViewBase> RebuildListWidget() override;

private:
    bool bUsesPieColumns = false;
};

