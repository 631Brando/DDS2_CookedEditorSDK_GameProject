#pragma once
#include "CoreMinimal.h"
#include "Components/RichTextBlockImageDecorator.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=UMG -ObjectName=RichTextBlockImageDecorator -FallbackName=RichTextBlockImageDecorator
#include "PadGlyphRichTextDecorator.generated.h"

UCLASS(Abstract, Blueprintable)
class DRUGDEALERSIMULATOR2_API UPadGlyphRichTextDecorator : public URichTextBlockImageDecorator {
    GENERATED_BODY()
public:
    UPadGlyphRichTextDecorator();

    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool UsesPlayStationImages() const;
    
};

