#pragma once
#include "CoreMinimal.h"
#include "BlueprintDataDefinitions.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=AdvancedSessions -ObjectName=BPUniqueNetId -FallbackName=BPUniqueNetId
#include "UObject/NoExportTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CoreUObject -ObjectName=Color -FallbackName=Color
#include "Kismet/BlueprintFunctionLibrary.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=BlueprintFunctionLibrary -FallbackName=BlueprintFunctionLibrary
#include "GameFramework/OnlineReplStructs.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=Engine -ObjectName=UniqueNetIdRepl -FallbackName=UniqueNetIdRepl
#include "InputCoreTypes.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=InputCore -ObjectName=Key -FallbackName=Key
#include "DdsSessionPropertyKeyPair.h"
#include "SaleCalendarData.h"
#include "SortSaleCalendarDataPredicateDelegate.h"
#include "BlueprintCPPHelperLibrary.generated.h"

UCLASS(Blueprintable)
class DRUGDEALERSIMULATOR2_API UBlueprintCPPHelperLibrary : public UBlueprintFunctionLibrary {
    GENERATED_BODY()
public:
    UBlueprintCPPHelperLibrary();

private:
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static FString UniqueNetIdReplToString(const FUniqueNetIdRepl& UniqueNetId);
    
    UFUNCTION(BlueprintCallable)
    static TArray<FSaleCalendarData> SortSaleCalendarData(const TArray<FSaleCalendarData>& SaleCalendar, FSortSaleCalendarDataPredicate Predicate);
    
    UFUNCTION(BlueprintCallable)
    static bool SaveArrayToFile(const TArray<FString>& StringArray, const FString& Filename);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static TArray<FString> RemoveLegacySaveDuplicates(const TArray<FString>& Paths);
    
    UFUNCTION(BlueprintCallable)
    static TArray<FString> ReadPathFolders(const FString& DirectoryPath);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static FDdsSessionPropertyKeyPair MakeDdsLiteralSessionPropertyString(FName Key, const FString& Value);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static FDdsSessionPropertyKeyPair MakeDdsLiteralSessionPropertyInt(FName Key, int32 Value);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool IsWithEditor();
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static bool IsValidUniqueNetIdRepl(const FUniqueNetIdRepl& UniqueNetId);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static FText GetTextFromStringTable(FName TableId, const FString& Key);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static FName GetKeyFName(const FKey& Key);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static FString GetGPUBrandName();
    
    UFUNCTION(BlueprintCallable)
    static FString GetAppVersion();
    
    UFUNCTION(BlueprintCallable)
    static FString GenerateSafeFileName(FText InputText);
    
    UFUNCTION(BlueprintCallable)
    static FString EncodeSessionPassword(FText Password);
    
    UFUNCTION(BlueprintCallable)
    static TArray<uint8> ConvertColorsToBytes(TArray<FColor> Colors, int32 Size);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static FBPUniqueNetId Conv_UniqueNetIdReplToBPUniqueNetId(const FUniqueNetIdRepl& UniqueNetId);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static FUniqueNetIdRepl Conv_BPUniqueNetIdToUniqueNetIdRepl(const FBPUniqueNetId& BPUniqueNetId);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static int32 CompareFText(const FText& A, const FText& B);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static int32 CompareFString(const FString& A, const FString& B);
    
    UFUNCTION(BlueprintCallable, BlueprintPure)
    static int32 CompareFName(const FName& A, const FName& B);
    
};

