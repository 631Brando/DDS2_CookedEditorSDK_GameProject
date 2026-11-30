#include "InputGlyphDatabase.h"

UInputGlyphDatabase::UInputGlyphDatabase() {
}

TArray<FActionBarGlyphData> UInputGlyphDatabase::ResolveInputHintTokens(const TArray<FActionBarInputHintToken>& Tokens, EActionBarInputDeviceType DeviceType) const {
    return TArray<FActionBarGlyphData>();
}

FActionBarGlyphData UInputGlyphDatabase::ResolveInputHintToken(const FActionBarInputHintToken& Token, EActionBarInputDeviceType DeviceType) const {
    return FActionBarGlyphData{};
}

TArray<FActionBarGlyphData> UInputGlyphDatabase::ResolveGlyphs(const TArray<FKey>& Keys, EActionBarInputDeviceType DeviceType) const {
    return TArray<FActionBarGlyphData>();
}

FActionBarGlyphData UInputGlyphDatabase::ResolveGlyph(const FKey& Key, EActionBarInputDeviceType DeviceType) const {
    return FActionBarGlyphData{};
}

bool UInputGlyphDatabase::HasGlyph(const FKey& Key, EActionBarInputDeviceType DeviceType) const {
    return false;
}

UTexture2D* UInputGlyphDatabase::FindGlyphTexture(const FKey& Key, EActionBarInputDeviceType DeviceType) const {
    return NULL;
}


