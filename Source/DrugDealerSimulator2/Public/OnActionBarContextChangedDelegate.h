#pragma once
#include "CoreMinimal.h"
#include "OnActionBarContextChangedDelegate.generated.h"

class UActionBarContext;

UDELEGATE(BlueprintCallable) DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnActionBarContextChanged, UActionBarContext*, Context);

