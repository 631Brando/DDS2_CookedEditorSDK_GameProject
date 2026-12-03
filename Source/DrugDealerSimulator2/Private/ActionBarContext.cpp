#include "ActionBarContext.h"
#include "PieActionBar.h"

UActionBarContext::UActionBarContext() {
}

TArray<UActionBarActionData*> UActionBarContext::GetActions() const {
    return PieActionBar::IsRequested() ? Actions : TArray<UActionBarActionData*>();
}


