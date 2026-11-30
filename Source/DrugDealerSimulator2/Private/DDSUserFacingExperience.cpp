#include "DDSUserFacingExperience.h"

UDDSUserFacingExperience::UDDSUserFacingExperience() {
    this->MaxPlayerCount = 6;
}

UCommonSession_HostSessionRequest* UDDSUserFacingExperience::CreateHostingRequest() const {
    return NULL;
}


