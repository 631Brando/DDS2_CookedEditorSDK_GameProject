#include "OnlinePlatformHelperSubsystem.h"

UOnlinePlatformHelperSubsystem::UOnlinePlatformHelperSubsystem() {
    this->LocalPlr = NULL;
    this->bIsJoiningSession = false;
}

void UOnlinePlatformHelperSubsystem::ShowProfileUI(UObject* WorldContextObject, const FUniqueNetIdRepl& Requestor, const FUniqueNetIdRepl& Requestee) {
}

void UOnlinePlatformHelperSubsystem::SetUsingMultiplayerFeatures(bool bUsingMP) {
}

void UOnlinePlatformHelperSubsystem::PsSubscriptionCheck() {
}

bool UOnlinePlatformHelperSubsystem::IsConnectedToNetwork() {
    return false;
}

void UOnlinePlatformHelperSubsystem::GetSessionState(UObject* WorldContextObject, EDdsOnlineSessionState& SessionState) {
}

void UOnlinePlatformHelperSubsystem::FindAllDdsSessions() {
}

void UOnlinePlatformHelperSubsystem::DestroySession() {
}

void UOnlinePlatformHelperSubsystem::DdsJoinSession(const FBlueprintSessionResult& OnlineSession) {
}

void UOnlinePlatformHelperSubsystem::CreateDdsSession(FDdsUserSessionSettings UserSessionData) {
}

void UOnlinePlatformHelperSubsystem::CheckUserLoggedIn() {
}

void UOnlinePlatformHelperSubsystem::AttemptLocalPlayerSet() {
}

void UOnlinePlatformHelperSubsystem::AttemptAutoLogin() {
}


