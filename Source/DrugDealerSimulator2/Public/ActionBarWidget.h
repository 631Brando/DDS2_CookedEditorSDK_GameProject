#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=UMG -ObjectName=UserWidget -FallbackName=UserWidget
#include "ActionBarEntryData.h"
#include "Templates/SubclassOf.h"
#include "ActionBarWidget.generated.h"

class UActionBarEntryWidget;
class UPanelWidget;

UCLASS(Abstract, Blueprintable, EditInlineNew)
class DRUGDEALERSIMULATOR2_API UActionBarWidget : public UUserWidget {
    GENERATED_BODY()
public:
protected:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TSubclassOf<UActionBarEntryWidget> EntryWidgetClass;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, meta=(AllowPrivateAccess=true))
    UPanelWidget* EntriesPanel;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TArray<FActionBarEntryData> CurrentEntries;
    
public:
    UActionBarWidget();

    UFUNCTION(BlueprintCallable)
    void SetEntries(const TArray<FActionBarEntryData>& Entries);
    
    UFUNCTION(BlueprintCallable)
    void RefreshFromSubsystem();
    
protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

    UFUNCTION(BlueprintCallable, BlueprintImplementableEvent)
    void OnEntriesRefreshed(const TArray<FActionBarEntryData>& Entries);
    
    UFUNCTION(BlueprintCallable)
    void HandleActionBarEntriesChanged(const TArray<FActionBarEntryData>& Entries);
    
};

