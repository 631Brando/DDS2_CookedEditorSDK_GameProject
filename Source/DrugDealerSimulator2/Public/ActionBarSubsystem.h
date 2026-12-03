#pragma once
#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=LocalPlayerSubsystem -FallbackName=LocalPlayerSubsystem
#include "InputCoreTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=InputCore -ObjectName=Key -FallbackName=Key
#include "ActionBarEntryData.h"
#include "EActionBarInputDeviceType.h"
#include "OnActionBarContextChangedDelegate.h"
#include "OnActionBarEntriesChangedDelegate.h"
#include "ActionBarSubsystem.generated.h"

class UActionBarActionData;
class UActionBarContext;
class UImage;
class UInputGlyphDatabase;

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UActionBarSubsystem : public ULocalPlayerSubsystem {
    GENERATED_BODY()
public:
    UPROPERTY(BlueprintAssignable, BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FOnActionBarEntriesChanged OnActionBarEntriesChanged;
    
    UPROPERTY(BlueprintAssignable, BlueprintReadWrite, EditAnywhere, meta=(AllowPrivateAccess=true))
    FOnActionBarContextChanged OnActionBarContextChanged;
    
private:
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    UActionBarContext* CurrentContext;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    TArray<UActionBarActionData*> ActiveActions;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    UInputGlyphDatabase* GlyphDatabase;
    
    UPROPERTY(BlueprintReadWrite, EditAnywhere, Transient, meta=(AllowPrivateAccess=true))
    TArray<FActionBarEntryData> CurrentEntries;
    
public:
    UActionBarSubsystem();
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable)
    static void ShowGamepadGlyph(UImage* Image, FKey Key);
    
    UFUNCTION(BlueprintCallable)
    bool ShowAction(UActionBarActionData* ActionData, bool bRefreshImmediately);
    
    UFUNCTION(BlueprintCallable)
    void SetGlyphDatabase(UInputGlyphDatabase* NewGlyphDatabase, bool bRefreshImmediately);
    
    UFUNCTION(BlueprintCallable)
    void SetContext(UActionBarContext* NewContext, bool bRefreshImmediately);
    
    UFUNCTION(BlueprintCallable)
    bool SetActionShown(UActionBarActionData* ActionData, bool bShown, bool bRefreshImmediately);
    
    UFUNCTION(BlueprintCallable)
    void Refresh();
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    bool IsActionVisible(UActionBarActionData* ActionData) const;
    
    UFUNCTION(BlueprintCallable)
    bool HideAction(UActionBarActionData* ActionData, bool bRefreshImmediately);
    
private:
    UFUNCTION(BlueprintCallable)
    void HandleInputDeviceChanged(EActionBarInputDeviceType PreviousDevice, EActionBarInputDeviceType NewDevice);
    
    UFUNCTION(BlueprintCallable)
    void HandleEnhancedInputMappingsRebuilt();
    
public:
    UFUNCTION(BlueprintCallable, BlueprintPure)
    UInputGlyphDatabase* GetGlyphDatabase() const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    TArray<FActionBarEntryData> GetCurrentEntries() const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    UActionBarContext* GetCurrentContext() const;
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    TArray<UActionBarActionData*> GetActiveActions() const;
    
    UFUNCTION(BlueprintCallable)
    void Clear();
    
};

