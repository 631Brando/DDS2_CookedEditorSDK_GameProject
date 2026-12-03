#pragma once
#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CoreUObject -ObjectName=InputDeviceId -FallbackName=InputDeviceId
#include "UObject/NoExportTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CoreUObject -ObjectName=PlatformUserId -FallbackName=PlatformUserId
#include "Subsystems/LocalPlayerSubsystem.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=LocalPlayerSubsystem -FallbackName=LocalPlayerSubsystem
#include "EActionBarInputDeviceType.h"
#include "OnActionBarInputDeviceChangedDelegate.h"
#include "ActionBarInputDeviceManager.generated.h"

class UGameViewportClient;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UActionBarInputDeviceManager : public ULocalPlayerSubsystem {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintAssignable, BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FOnActionBarInputDeviceChanged OnInputDeviceChanged;
    
private:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    EActionBarInputDeviceType CurrentInputDeviceType;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    EActionBarInputDeviceType DefaultGamepadGlyphDevice;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    EActionBarInputDeviceType LastGamepadDeviceType;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    UGameViewportClient* BoundViewportClient;
    
public:
    UActionBarInputDeviceManager();
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable)
    void SetDefaultGamepadGlyphDevice(EActionBarInputDeviceType NewDefaultGamepadGlyphDevice);
    
    UFUNCTION(BlueprintCallable)
    void SetCurrentInputDeviceType(EActionBarInputDeviceType NewDeviceType);
    
    UFUNCTION(BlueprintCallable)
    void RefreshFromInputDeviceSubsystem();
    
private:
    UFUNCTION(BlueprintCallable)
    void HandleHardwareInputDeviceChanged(FPlatformUserId UserId, FInputDeviceId DeviceID);
    
public:
    UFUNCTION(BlueprintCallable, BlueprintPure)
    EActionBarInputDeviceType GetGamepadGlyphDeviceType() const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    EActionBarInputDeviceType GetCurrentInputDeviceType() const;
    
};

