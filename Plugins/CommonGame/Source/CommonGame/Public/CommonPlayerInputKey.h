#pragma once
#include "CoreMinimal.h"
#include "CommonInputTypeEnum.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonInput -ObjectName=ECommonInputType -FallbackName=ECommonInputType
#include "CommonUserWidget.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonUI -ObjectName=CommonUserWidget -FallbackName=CommonUserWidget
#include "UObject/NoExportTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CoreUObject -ObjectName=Vector2D -FallbackName=Vector2D
#include "InputCoreTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=InputCore -ObjectName=Key -FallbackName=Key
#include "Layout/Margin.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=SlateCore -ObjectName=Margin -FallbackName=Margin
#include "Styling/SlateBrush.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=SlateCore -ObjectName=SlateBrush -FallbackName=SlateBrush
#include "Fonts/SlateFontInfo.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=SlateCore -ObjectName=SlateFontInfo -FallbackName=SlateFontInfo
#include "ECommonKeybindForcedHoldStatus.h"
#include "MeasuredText.h"
#include "CommonPlayerInputKey.generated.h"

class UMaterialInstanceDynamic;

UCLASS(Abstract, Blueprintable, EditInlineNew)
class COMMONGAME_API UCommonPlayerInputKey : public UCommonUserWidget {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FName BoundAction;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    float AxisScale;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FKey BoundKeyFallback;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    ECommonInputType InputTypeOverride;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FName PresetNameOverride;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    ECommonKeybindForcedHoldStatus ForcedHoldKeybindStatus;
    
protected:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bIsHoldKeybind;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    bool bShowKeybindBorder;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    FVector2D FrameSize;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bShowTimeCountDown;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FKey BoundKey;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FSlateBrush HoldProgressBrush;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FSlateBrush KeyBindTextBorder;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    bool bShowUnboundStatus;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FSlateFontInfo KeyBindTextFont;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FSlateFontInfo CountdownTextFont;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    FMeasuredText CountdownText;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    FMeasuredText KeybindText;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    FMargin KeybindTextPadding;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    FVector2D KeybindFrameMinimumSize;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FName PercentageMaterialParameterName;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    UMaterialInstanceDynamic* ProgressPercentageMID;
    
private:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    FSlateBrush CachedKeyBrush;
    
public:
    UCommonPlayerInputKey();

    UFUNCTION(BlueprintCallable)
    void UpdateKeybindWidget();
    
    UFUNCTION(BlueprintCallable)
    void StopHoldProgress(FName HoldActionName, bool bCompletedSuccessfully);
    
    UFUNCTION(BlueprintCallable)
    void StartHoldProgress(FName HoldActionName, float HoldDuration);
    
    UFUNCTION(BlueprintCallable)
    void SetShowProgressCountDown(bool bShow);
    
    UFUNCTION(BlueprintCallable)
    void SetPresetNameOverride(const FName NewValue);
    
    UFUNCTION(BlueprintCallable)
    void SetForcedHoldKeybindStatus(ECommonKeybindForcedHoldStatus InForcedHoldKeybindStatus);
    
    UFUNCTION(BlueprintCallable)
    void SetForcedHoldKeybind(bool InForcedHoldKeybind);
    
    UFUNCTION(BlueprintCallable)
    void SetBoundKey(FKey NewBoundAction);
    
    UFUNCTION(BlueprintCallable)
    void SetBoundAction(FName NewBoundAction);
    
    UFUNCTION(BlueprintCallable)
    void SetAxisScale(const float NewValue);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool IsHoldKeybind() const;
    
    UFUNCTION(BlueprintCallable)
    bool IsBoundKeyValid() const;
    
};

