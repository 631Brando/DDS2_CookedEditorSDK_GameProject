#include "PadGlyphRichTextDecorator.h"

UPadGlyphRichTextDecorator::UPadGlyphRichTextDecorator() : URichTextBlockImageDecorator(FObjectInitializer::Get()) {
}

bool UPadGlyphRichTextDecorator::UsesPlayStationImages() const {
    return false;
}


