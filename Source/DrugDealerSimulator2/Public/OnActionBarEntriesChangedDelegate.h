#pragma once
#include "CoreMinimal.h"
#include "ActionBarEntryData.h"
#include "OnActionBarEntriesChangedDelegate.generated.h"

UDELEGATE(BlueprintCallable) DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnActionBarEntriesChanged, const TArray<FActionBarEntryData>&, Entries);

