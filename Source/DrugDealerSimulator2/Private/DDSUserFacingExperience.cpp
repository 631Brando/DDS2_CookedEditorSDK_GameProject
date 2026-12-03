#include "DDSUserFacingExperience.h"
#include "CommonSession_HostSessionRequest.h"
#include "PieOrdinaryCraft.h"

UDDSUserFacingExperience::UDDSUserFacingExperience() {
    this->MaxPlayerCount = 6;
}

UCommonSession_HostSessionRequest* UDDSUserFacingExperience::CreateHostingRequest() const {
    if (!PieOrdinaryCraft::IsRequested() || !MapID.IsValid() || MaxPlayerCount <= 0)
    {
        return nullptr;
    }
    auto* Request = NewObject<UCommonSession_HostSessionRequest>();
    Request->MapID = MapID;
    Request->MaxPlayerCount = MaxPlayerCount;
    Request->OnlineMode = ECommonSessionOnlineMode::Offline;
    Request->bUseLobbies = false;
    return Request;
}


