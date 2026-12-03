#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=UMG -ObjectName=UserWidget -FallbackName=UserWidget
#include "ActionBarGlyphData.h"
#include "InputGlyphWidget.generated.h"

class UImage;
class UTextBlock;

UCLASS(Abstract, Blueprintable, EditInlineNew)
class DRUGDEALERSIMULATOR2_API UInputGlyphWidget : public UUserWidget {
    GENERATED_BODY()
public:
protected:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, meta=(AllowPrivateAccess=true))
    UImage* GlyphImage;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Instanced, meta=(AllowPrivateAccess=true))
    UTextBlock* GlyphText;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FActionBarGlyphData GlyphData;
    
public:
    UInputGlyphWidget();

    UFUNCTION(BlueprintCallable)
    void SetGlyphData(const FActionBarGlyphData& NewGlyphData);
    
protected:
    UFUNCTION(BlueprintCallable, BlueprintImplementableEvent)
    void OnGlyphDataAssigned(const FActionBarGlyphData& NewGlyphData);
    
public:
    UFUNCTION(BlueprintCallable, BlueprintPure)
    FActionBarGlyphData GetGlyphData() const;
    
};

