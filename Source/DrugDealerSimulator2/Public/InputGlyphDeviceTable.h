#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=InputCore -ObjectName=Key -FallbackName=Key
#include "EActionBarInputDeviceType.h"
#include "InputGlyphDeviceTable.generated.h"

class UTexture2D;

USTRUCT(BlueprintType)
struct FInputGlyphDeviceTable {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    EActionBarInputDeviceType DeviceType;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TMap<FKey, UTexture2D*> Glyphs;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    UTexture2D* FallbackGlyph;
    
    DRUGDEALERSIMULATOR2_API FInputGlyphDeviceTable();
};

