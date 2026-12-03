#include "PadGlyphRichTextDecorator.h"
#include "ActionBarInputDeviceManager.h"
#include "Components/Widget.h"
#include "PieActionBar.h"

UPadGlyphRichTextDecorator::UPadGlyphRichTextDecorator() : URichTextBlockImageDecorator(FObjectInitializer::Get()) {
}

bool UPadGlyphRichTextDecorator::UsesPlayStationImages() const {
    const UWidget* Owner = GetTypedOuter<UWidget>();
    const ULocalPlayer* Player = Owner ? Owner->GetOwningLocalPlayer() : nullptr;
    if (!PieActionBar::IsEnabled(Player))
    {
        return false;
    }
    const auto* Devices = Player->GetSubsystem<UActionBarInputDeviceManager>();
    return Devices && Devices->GetGamepadGlyphDeviceType() == EActionBarInputDeviceType::PlayStation;
}


