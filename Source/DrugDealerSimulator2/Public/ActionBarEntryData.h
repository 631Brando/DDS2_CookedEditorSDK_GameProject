#pragma once
#include "CoreMinimal.h"
#include "ActionBarGlyphData.h"
#include "ActionBarEntryData.generated.h"

class UActionBarActionData;
class UInputAction;

USTRUCT(BlueprintType)
struct FActionBarEntryData {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    UActionBarActionData* ActionData;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FText DisplayName;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    UInputAction* InputAction;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    int32 Priority;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TArray<FActionBarGlyphData> Glyphs;
    
    DRUGDEALERSIMULATOR2_API FActionBarEntryData();
};

