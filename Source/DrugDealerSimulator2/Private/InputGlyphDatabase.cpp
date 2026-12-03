#include "InputGlyphDatabase.h"
#include "Engine/Texture2D.h"
#include "PieActionBar.h"

namespace
{
const FInputGlyphDeviceTable* FindDeviceTable(const UInputGlyphDatabase& Database, EActionBarInputDeviceType DeviceType)
{
    return Database.DeviceGlyphTables.FindByPredicate(
        [DeviceType](const FInputGlyphDeviceTable& Table) { return Table.DeviceType == DeviceType; });
}
}

UInputGlyphDatabase::UInputGlyphDatabase() {
}

TArray<FActionBarGlyphData> UInputGlyphDatabase::ResolveInputHintTokens(const TArray<FActionBarInputHintToken>& Tokens, EActionBarInputDeviceType DeviceType) const {
    TArray<FActionBarGlyphData> Glyphs;
    if (PieActionBar::IsRequested()) {
        Glyphs.Reserve(Tokens.Num());
        for (const FActionBarInputHintToken& Token : Tokens) {
            FActionBarGlyphData Glyph = ResolveInputHintToken(Token, DeviceType);
            if (Glyph.Texture || !Glyph.DisplayText.IsEmpty()) Glyphs.Add(MoveTemp(Glyph));
        }
    }
    return Glyphs;
}

FActionBarGlyphData UInputGlyphDatabase::ResolveInputHintToken(const FActionBarInputHintToken& Token, EActionBarInputDeviceType DeviceType) const {
    if (!PieActionBar::IsRequested()) return {};
    if (Token.Type == EActionBarInputHintTokenType::Key) return ResolveGlyph(Token.Key, DeviceType);

    FActionBarGlyphData Glyph;
    Glyph.DeviceType = DeviceType;
    Glyph.DisplayText = Token.Text;
    Glyph.bIsTextOnly = true;
    return Glyph;
}

TArray<FActionBarGlyphData> UInputGlyphDatabase::ResolveGlyphs(const TArray<FKey>& Keys, EActionBarInputDeviceType DeviceType) const {
    TArray<FActionBarGlyphData> Glyphs;
    if (PieActionBar::IsRequested()) {
        Glyphs.Reserve(Keys.Num());
        for (const FKey& Key : Keys) {
            if (Key.IsValid()) Glyphs.Add(ResolveGlyph(Key, DeviceType));
        }
    }
    return Glyphs;
}

FActionBarGlyphData UInputGlyphDatabase::ResolveGlyph(const FKey& Key, EActionBarInputDeviceType DeviceType) const {
    if (!PieActionBar::IsRequested() || !Key.IsValid()) return {};

    FActionBarGlyphData Glyph;
    Glyph.Key = Key;
    Glyph.DeviceType = DeviceType;
    Glyph.DisplayText = Key.GetDisplayName(false);
    Glyph.Texture = FindGlyphTexture(Key, DeviceType);
    if (!Glyph.Texture) {
        if (const FInputGlyphDeviceTable* Table = FindDeviceTable(*this, DeviceType)) {
            Glyph.Texture = Table->FallbackGlyph;
        }
    }
    Glyph.bIsTextOnly = Glyph.Texture == nullptr;
    if (Glyph.Texture) {
        Glyph.Brush.DrawAs = ESlateBrushDrawType::Image;
        Glyph.Brush.SetResourceObject(Glyph.Texture);
        if (GlyphBrushImageSize.X > 0.0 && GlyphBrushImageSize.Y > 0.0) {
            Glyph.Brush.SetImageSize(GlyphBrushImageSize);
        }
    }
    return Glyph;
}

bool UInputGlyphDatabase::HasGlyph(const FKey& Key, EActionBarInputDeviceType DeviceType) const {
    return FindGlyphTexture(Key, DeviceType) != nullptr;
}

UTexture2D* UInputGlyphDatabase::FindGlyphTexture(const FKey& Key, EActionBarInputDeviceType DeviceType) const {
    if (!PieActionBar::IsRequested() || !Key.IsValid()) return nullptr;
    const FInputGlyphDeviceTable* Table = FindDeviceTable(*this, DeviceType);
    UTexture2D* const* Texture = Table ? Table->Glyphs.Find(Key) : nullptr;
    return Texture ? *Texture : nullptr;
}


