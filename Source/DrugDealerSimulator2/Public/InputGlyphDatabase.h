#pragma once
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CoreUObject -ObjectName=Vector2D -FallbackName=Vector2D
#include "Engine/DataAsset.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=PrimaryDataAsset -FallbackName=PrimaryDataAsset
#include "InputCoreTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=InputCore -ObjectName=Key -FallbackName=Key
#include "ActionBarGlyphData.h"
#include "ActionBarInputHintToken.h"
#include "EActionBarInputDeviceType.h"
#include "InputGlyphDeviceTable.h"
#include "InputGlyphDatabase.generated.h"

class UTexture2D;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UInputGlyphDatabase : public UPrimaryDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FVector2D GlyphBrushImageSize;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TArray<FInputGlyphDeviceTable> DeviceGlyphTables;
    
    UInputGlyphDatabase();

    UFUNCTION(BlueprintCallable, BlueprintPure)
    TArray<FActionBarGlyphData> ResolveInputHintTokens(const TArray<FActionBarInputHintToken>& Tokens, EActionBarInputDeviceType DeviceType) const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    FActionBarGlyphData ResolveInputHintToken(const FActionBarInputHintToken& Token, EActionBarInputDeviceType DeviceType) const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    TArray<FActionBarGlyphData> ResolveGlyphs(const TArray<FKey>& Keys, EActionBarInputDeviceType DeviceType) const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    FActionBarGlyphData ResolveGlyph(const FKey& Key, EActionBarInputDeviceType DeviceType) const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool HasGlyph(const FKey& Key, EActionBarInputDeviceType DeviceType) const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    UTexture2D* FindGlyphTexture(const FKey& Key, EActionBarInputDeviceType DeviceType) const;
    
};

