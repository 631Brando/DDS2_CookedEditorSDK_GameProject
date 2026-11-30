#pragma once
#include "CoreMinimal.h"
#include "CommonActivatableWidget.h" // was: CROSS-MODULE INCLUDE V2: -ModuleName=CommonUI -ObjectName=CommonActivatableWidget -FallbackName=CommonActivatableWidget
#include "CommonGameDialog.generated.h"

UCLASS(Abstract, Blueprintable, EditInlineNew)
class COMMONGAME_API UCommonGameDialog : public UCommonActivatableWidget {
    GENERATED_BODY()
public:
    UCommonGameDialog();

};

