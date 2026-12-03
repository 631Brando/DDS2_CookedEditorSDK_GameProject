#include "BlueprintCPPHelperLibrary.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "Misc/SecureHash.h"
#include "PieActionBar.h"
#include "PieOrdinaryCraft.h"

UBlueprintCPPHelperLibrary::UBlueprintCPPHelperLibrary() {
}

FString UBlueprintCPPHelperLibrary::UniqueNetIdReplToString(const FUniqueNetIdRepl& UniqueNetId) {
    return TEXT("");
}

TArray<FSaleCalendarData> UBlueprintCPPHelperLibrary::SortSaleCalendarData(const TArray<FSaleCalendarData>& SaleCalendar, FSortSaleCalendarDataPredicate Predicate) {
    if (!PieOrdinaryCraft::IsRequested())
    {
        return {};
    }
    TArray<FSaleCalendarData> Sorted = SaleCalendar;
    if (Predicate.IsBound())
    {
        Sorted.StableSort([&Predicate](const FSaleCalendarData& A, const FSaleCalendarData& B)
        {
            return Predicate.Execute(A, B);
        });
    }
    return Sorted;
}

bool UBlueprintCPPHelperLibrary::SaveArrayToFile(const TArray<FString>& StringArray, const FString& Filename) {
    if (!PieOrdinaryCraft::IsRequested() || Filename.IsEmpty())
    {
        return false;
    }
    const FString Saved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
    FString Target = FPaths::ConvertRelativePathToFull(Saved, Filename + TEXT(".txt"));
    if (!FPaths::CollapseRelativeDirectories(Target) || !FPaths::IsUnderDirectory(Target, Saved))
    {
        return false;
    }
    return FFileHelper::SaveStringToFile(FString::Join(StringArray, TEXT("\n")), *Target);
}

TArray<FString> UBlueprintCPPHelperLibrary::RemoveLegacySaveDuplicates(const TArray<FString>& Paths) {
    if (!PieOrdinaryCraft::IsRequested())
    {
        return {};
    }
    TSet<FString> CurrentSaves;
    for (const FString& Path : Paths)
    {
        if (FPaths::GetExtension(Path).Equals(TEXT("sav"), ESearchCase::IgnoreCase))
        {
            CurrentSaves.Add(FPaths::GetBaseFilename(Path, false));
        }
    }

    TArray<FString> Filtered;
    Filtered.Reserve(Paths.Num());
    for (const FString& Path : Paths)
    {
        if (!FPaths::GetExtension(Path).Equals(TEXT("save"), ESearchCase::IgnoreCase) ||
            !CurrentSaves.Contains(FPaths::GetBaseFilename(Path, false)))
        {
            Filtered.Add(Path);
        }
    }
    return Filtered;
}

TArray<FString> UBlueprintCPPHelperLibrary::ReadPathFolders(const FString& DirectoryPath) {
    TArray<FString> Names;
    if (!PieOrdinaryCraft::IsRequested() || DirectoryPath.IsEmpty())
    {
        return Names;
    }
    FString FullPath = FPaths::ConvertRelativePathToFull(DirectoryPath);
    if (FPaths::CollapseRelativeDirectories(FullPath) &&
        (FPaths::IsUnderDirectory(FullPath, FPaths::ConvertRelativePathToFull(FPaths::ProjectDir())) ||
         FPaths::IsUnderDirectory(FullPath, FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()))))
    {
        IFileManager::Get().FindFiles(Names, *FPaths::Combine(FullPath, TEXT("*")), false, true);
    }
    return Names;
}

FDdsSessionPropertyKeyPair UBlueprintCPPHelperLibrary::MakeDdsLiteralSessionPropertyString(FName Key, const FString& Value) {
    FDdsSessionPropertyKeyPair Property;
    if (PieOrdinaryCraft::IsRequested())
    {
        Property.Key = Key;
        Property.StringValue = Value;
    }
    return Property;
}

FDdsSessionPropertyKeyPair UBlueprintCPPHelperLibrary::MakeDdsLiteralSessionPropertyInt(FName Key, int32 Value) {
    FDdsSessionPropertyKeyPair Property;
    if (PieOrdinaryCraft::IsRequested())
    {
        Property.Key = Key;
        Property.IntValue = Value;
        Property.bIsInt = true;
    }
    return Property;
}

bool UBlueprintCPPHelperLibrary::IsWithEditor() {
    return PieOrdinaryCraft::IsRequested() && GIsEditor;
}

bool UBlueprintCPPHelperLibrary::IsValidUniqueNetIdRepl(const FUniqueNetIdRepl& UniqueNetId) {
    return PieOrdinaryCraft::IsRequested() && UniqueNetId.IsValid();
}

FText UBlueprintCPPHelperLibrary::GetTextFromStringTable(FName TableId, const FString& Key) {
    if ((!PieOrdinaryCraft::IsRequested() && !PieActionBar::IsRequested()) || TableId.IsNone() || Key.IsEmpty()) {
        return FText::GetEmpty();
    }
    return FText::FromStringTable(TableId, Key);
}

FName UBlueprintCPPHelperLibrary::GetKeyFName(const FKey& Key) {
#if WITH_EDITOR
    static const bool bEnable = FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEActionBar"));
    if (bEnable)
    {
        return Key.GetFName();
    }
#endif
    return NAME_None;
}

FString UBlueprintCPPHelperLibrary::GetGPUBrandName() {
    return PieOrdinaryCraft::IsRequested() ? FPlatformMisc::GetPrimaryGPUBrand() : FString();
}

FString UBlueprintCPPHelperLibrary::GetAppVersion() {
    FString Version;
    if (PieOrdinaryCraft::IsRequested() && GConfig)
    {
        GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
    }
    return Version;
}

FString UBlueprintCPPHelperLibrary::GenerateSafeFileName(FText InputText) {
    if (!PieOrdinaryCraft::IsRequested())
    {
        return {};
    }
    FString Name = FPaths::MakeValidFileName(InputText.ToString().TrimStartAndEnd(), TEXT('_'));
    while (Name.EndsWith(TEXT(".")) || Name.EndsWith(TEXT(" ")))
    {
        Name.LeftChopInline(1);
    }
    if (Name.IsEmpty())
    {
        return {};
    }
    FString Stem;
    if (!Name.Split(TEXT("."), &Stem, nullptr))
    {
        Stem = Name;
    }
    Stem = Stem.TrimEnd().ToUpper();
    const bool Reserved = Stem == TEXT("CON") || Stem == TEXT("PRN") || Stem == TEXT("AUX") || Stem == TEXT("NUL") ||
        (Stem.Len() == 4 && (Stem.StartsWith(TEXT("COM")) || Stem.StartsWith(TEXT("LPT"))) &&
            Stem[3] >= TEXT('1') && Stem[3] <= TEXT('9'));
    return Reserved ? TEXT("_") + Name : Name;
}

FString UBlueprintCPPHelperLibrary::EncodeSessionPassword(FText Password) {
    return PieOrdinaryCraft::IsRequested() ? FMD5::HashAnsiString(*Password.ToString()) : FString();
}

TArray<uint8> UBlueprintCPPHelperLibrary::ConvertColorsToBytes(TArray<FColor> Colors, int32 Size) {
    TArray<uint8> Bytes;
    if (PieOrdinaryCraft::IsRequested() && Size > 0 &&
        static_cast<int64>(Size) * Size == Colors.Num() && Colors.Num() <= MAX_int32 / sizeof(FColor))
    {
        FImageUtils::ThumbnailCompressImageArray(Size, Size, Colors, Bytes);
    }
    return Bytes;
}

FBPUniqueNetId UBlueprintCPPHelperLibrary::Conv_UniqueNetIdReplToBPUniqueNetId(const FUniqueNetIdRepl& UniqueNetId) {
    FBPUniqueNetId Result;
    if (PieOrdinaryCraft::IsRequested() && UniqueNetId.IsV1() && UniqueNetId.IsValid()) {
        Result.SetUniqueNetId(UniqueNetId.GetV1Unsafe());
    }
    return Result;
}

FUniqueNetIdRepl UBlueprintCPPHelperLibrary::Conv_BPUniqueNetIdToUniqueNetIdRepl(const FBPUniqueNetId& BPUniqueNetId) {
    if (!PieOrdinaryCraft::IsRequested()) return {};

    const FUniqueNetId* Id = BPUniqueNetId.GetUniqueNetId();
    return Id && Id->IsValid() && Id->DoesSharedInstanceExist() ? FUniqueNetIdRepl(Id->AsShared()) : FUniqueNetIdRepl();
}

int32 UBlueprintCPPHelperLibrary::CompareFText(const FText& A, const FText& B) {
    return PieOrdinaryCraft::IsRequested() ? A.CompareTo(B) : 0;
}

int32 UBlueprintCPPHelperLibrary::CompareFString(const FString& A, const FString& B) {
    return PieOrdinaryCraft::IsRequested() ? A.Compare(B) : 0;
}

int32 UBlueprintCPPHelperLibrary::CompareFName(const FName& A, const FName& B) {
    return PieOrdinaryCraft::IsRequested() ? A.Compare(B) : 0;
}


