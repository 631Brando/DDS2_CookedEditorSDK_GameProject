#include "CommunicationManager.h"
#include "PieOrdinaryCraft.h"

UCommunicationManager::UCommunicationManager(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
}

bool UCommunicationManager::RespondToMessage(FGuid MessageGuid, const FString& ResponseTypeID, const FString& PlayerNetID) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) ||
        (ResponseTypeID != TEXT("CONFIRM") && ResponseTypeID != TEXT("DECLINE")))
    {
        return false;
    }

    FSMSData* Message = SMSDataList.Find(MessageGuid);
    if (!Message || Message->ResponseData.ReponseTargetID != TEXT("CLIENT") ||
        !Message->ResponseData.ReponseTypeID.IsEmpty() ||
        (!Message->SmsPlayerNetID.IsEmpty() && Message->SmsPlayerNetID != PlayerNetID))
    {
        return false;
    }

    FGuid ReferencedClient;
    if (!Message->SmsClientGuid.IsValid() ||
        !FGuid::Parse(Message->ResponseData.ReponseContent, ReferencedClient) ||
        ReferencedClient != Message->SmsClientGuid)
    {
        return false;
    }

    // The controller reads the saved response for feedback after this call returns.
    Message->ResponseData.ReponseTypeID = ResponseTypeID;
    Message->ResponseData.ReponsePlayerNetID = PlayerNetID;
    Message->SmsRead = true;
    const FMessageResponseData Response = Message->ResponseData;
    MessageResponseEvent(Response);
    MessagesUpdated();
    return true;
}

void UCommunicationManager::RegisterPlayerOnline(const FString& PlayerID) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || PlayerID.IsEmpty())
    {
        return;
    }

    FPlayerOnlineStatus& Status = PlayersOnlineList.FindOrAdd(PlayerID);
    Status.PlayerID = PlayerID;
    Status.PlayerOnline = true;
}

void UCommunicationManager::RedirectMessageToPlayer(FGuid MessageGuid, const FString& PlayerNetID) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || PlayerNetID.IsEmpty())
    {
        return;
    }

    if (FSMSData* Message = SMSDataList.Find(MessageGuid);
        Message && Message->SmsPlayerNetID != PlayerNetID)
    {
        Message->SmsPlayerNetID = PlayerNetID;
        MessagesUpdated();
    }
}



void UCommunicationManager::MarkSmsRead(FGuid Guid) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }

    if (FSMSData* Message = SMSDataList.Find(Guid); Message && !Message->SmsRead)
    {
        Message->SmsRead = true;
        MessagesUpdated();
    }
}

void UCommunicationManager::GetOnlinePlayerIDs(TArray<FString>& OutPlayers) {
    OutPlayers.Reset();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }
    for (const auto& Player : PlayersOnlineList)
    {
        if (Player.Value.PlayerOnline && !Player.Key.IsEmpty())
        {
            OutPlayers.Add(Player.Key);
        }
    }
}

void UCommunicationManager::GetNewSMSList(TArray<FSMSData>& SMSData) {
    SMSData.Reset();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }
    for (const auto& Entry : SMSDataList)
    {
        if (!Entry.Value.SmsRead)
        {
            SMSData.Add(Entry.Value);
        }
    }
}

TArray<FSMSListItem> UCommunicationManager::GetMessageList(const FString& PlayerNetID) {
    TArray<FSMSListItem> Messages;
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return Messages;
    }

    for (const TPair<FGuid, FSMSData>& Entry : SMSDataList)
    {
        const FSMSData& Data = Entry.Value;
        const bool bVisibleToPlayer = Data.SmsPlayerNetID.IsEmpty() || Data.SmsPlayerNetID == PlayerNetID;
        const bool bAnsweredClientMessage = Data.ResponseData.ReponseTargetID == TEXT("CLIENT") &&
            !Data.ResponseData.ReponseTypeID.IsEmpty();
        if (bVisibleToPlayer && !bAnsweredClientMessage)
        {
            FSMSListItem& Message = Messages.AddDefaulted_GetRef();
            Message.SmsGuid = Entry.Key;
            Message.SMSData = Entry.Value;
        }
    }
    return Messages;
}

void UCommunicationManager::GetCharacterSMSList(const FName& CharacterID, bool ReadOnly, TArray<FSMSData>& SMSData) {
    SMSData.Reset();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || CharacterID.IsNone())
    {
        return;
    }
    for (const auto& Entry : SMSDataList)
    {
        if (Entry.Value.SmsCharacter == CharacterID && (!ReadOnly || Entry.Value.SmsRead))
        {
            SMSData.Add(Entry.Value);
        }
    }
}

void UCommunicationManager::AddNewSms(FSMSData NewSmsData, bool& Success, FGuid& OutGuid) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }

    Success = false;
    OutGuid.Invalidate();
    if (NewSmsData.SmsContent.IsEmptyOrWhitespace())
    {
        return;
    }

    OutGuid = FGuid::NewGuid();
    SMSDataList.Add(OutGuid, MoveTemp(NewSmsData));
    Success = true;
    MessagesUpdated();
}


