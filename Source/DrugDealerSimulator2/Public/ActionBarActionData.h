#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=PrimaryDataAsset -FallbackName=PrimaryDataAsset
#include "ActionBarDeviceInputHintOverride.h"
#include "ActionBarInputHintToken.h"
#include "EActionBarInputDeviceType.h"
#include "Templates/SubclassOf.h"
#include "ActionBarActionData.generated.h"

class UInputAction;
class UUserWidget;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UActionBarActionData : public UPrimaryDataAsset {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FText DisplayName;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    UInputAction* InputAction;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    int32 Priority;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TArray<FActionBarDeviceInputHintOverride> DeviceInputHintOverrides;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TArray<FActionBarInputHintToken> DefaultInputHintOverride;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bHideWhenNoInputToShow;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    TSubclassOf<UUserWidget> ShowOnlyWhileWidgetShown;
    
    UActionBarActionData();

    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool HasInputHintOverrideForDevice(EActionBarInputDeviceType DeviceType) const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool HasInputHintOverride() const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    int32 GetPriority() const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    TArray<FActionBarInputHintToken> GetInputHintOverrideForDevice(EActionBarInputDeviceType DeviceType) const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    TArray<FActionBarInputHintToken> GetInputHintOverride() const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    UInputAction* GetInputAction() const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    FText GetDisplayName() const;
    
};

