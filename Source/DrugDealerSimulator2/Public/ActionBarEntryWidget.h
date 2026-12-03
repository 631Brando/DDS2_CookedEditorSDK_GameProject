#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=UMG -ObjectName=UserWidget -FallbackName=UserWidget
#include "ActionBarEntryData.h"
#include "Templates/SubclassOf.h"
#include "ActionBarEntryWidget.generated.h"

class UInputGlyphWidget;
class UPanelWidget;
class UTextBlock;

UCLASS(Abstract, Blueprintable, EditInlineNew)
class DRUGDEALERSIMULATOR2_API UActionBarEntryWidget : public UUserWidget {
    GENERATED_BODY()
public:
protected:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TSubclassOf<UInputGlyphWidget> GlyphWidgetClass;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, meta=(AllowPrivateAccess=true))
    UTextBlock* ActionNameText;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, meta=(AllowPrivateAccess=true))
    UPanelWidget* GlyphsPanel;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FActionBarEntryData EntryData;
    
public:
    UActionBarEntryWidget();

    UFUNCTION(BlueprintCallable)
    void SetEntryData(const FActionBarEntryData& NewEntryData);
    
protected:
    UFUNCTION(BlueprintCallable, BlueprintImplementableEvent)
    void OnEntryDataAssigned(const FActionBarEntryData& NewEntryData);
    
public:
    UFUNCTION(BlueprintCallable, BlueprintPure)
    FActionBarEntryData GetEntryData() const;
    
};

