#pragma once
#include "CoreMinimal.h"
#include "EActionBarInputDeviceType.h"
#include "OnActionBarInputDeviceChangedDelegate.generated.h"

UDELEGATE(BlueprintCallable) DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnActionBarInputDeviceChanged, EActionBarInputDeviceType, PreviousDevice, EActionBarInputDeviceType, NewDevice);

