#pragma once

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace PieActionBar
{
inline bool IsRequested()
{
#if WITH_EDITOR
    static const bool bRequested = FParse::Param(FCommandLine::Get(), TEXT("DDS2PIEActionBar"));
    return bRequested;
#else
    return false;
#endif
}

inline bool IsEnabled(const ULocalPlayer* Player)
{
    const UWorld* World = Player ? Player->GetWorld() : nullptr;
    return IsRequested() && World && World->WorldType == EWorldType::PIE &&
        World->GetNetMode() == NM_Standalone;
}
}
