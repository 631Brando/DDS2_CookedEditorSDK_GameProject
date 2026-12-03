#include "QuestManager.h"
#include "PieOrdinaryCraft.h"
#include "TaskData.h"

namespace
{
const FName ClientSaleTask(TEXT("TASK-SALE"));

bool IsTaskVisibleTo(const FTaskItemData& Task, const FString& PlayerID)
{
    return Task.TaskAssignedPlayers.IsEmpty() || Task.TaskAssignedPlayers == PlayerID;
}
}

UQuestManager::UQuestManager(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->TaskDatabase = NULL;
}



void UQuestManager::ShareTaskToPlayer(FGuid TaskGuid, bool Everyone, const FString& PlayerNetID) {
}

void UQuestManager::RegisterNewTask(FName TaskID, FGuid AssignedClient, const FString& AssignedPlayers, FText NameOverride, FText DescOverride, bool& Success, FGuid& NewGuid) {
    Success = false;
    NewGuid.Invalidate();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !TaskDatabase || TaskID.IsNone() ||
        (AssignedClient.IsValid() ? TaskClientMap.Contains(AssignedClient) : TaskNameMap.Contains(TaskID)))
    {
        return;
    }

    const FTaskData* Definition = TaskDatabase->FindRow<FTaskData>(TaskID, TEXT("PIE task registration"), false);
    if (!Definition || Definition->RequiredMoney != 0 || !Definition->RequiredItems.IsEmpty())
    {
        return;
    }
    const bool bClientSale = AssignedClient.IsValid();
    if ((bClientSale && TaskID != ClientSaleTask) ||
        (!bClientSale && (TaskID == ClientSaleTask || !AssignedPlayers.IsEmpty() ||
            Definition->SharingPolicy != ETaskSharePolicy::CartelTask || !Definition->OneTimeTask)))
    {
        return;
    }

    FTaskItemData Task;
    Task.TaskID = TaskID;
    Task.ClientGuid = AssignedClient;
    Task.TaskIntStatus = static_cast<int32>(ETaskStatus::Active);
    Task.TaskAssignedPlayers = AssignedPlayers;
    Task.TaskNameOverride = MoveTemp(NameOverride);
    Task.TaskDescOverride = MoveTemp(DescOverride);
    NewGuid = FGuid::NewGuid();
    TaskList.Add(NewGuid, MoveTemp(Task));
    if (bClientSale)
    {
        TaskClientMap.Add(AssignedClient, NewGuid);
    }
    else
    {
        TaskNameMap.Add(TaskID, NewGuid);
    }
    Success = true;
    TaskListUpdated();
}

ETaskStatus UQuestManager::GetTaskStatus(const FString& PlayerNetID, FName TaskID) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        const FGuid* Guid = TaskNameMap.Find(TaskID);
        const FTaskItemData* Task = Guid ? TaskList.Find(*Guid) : nullptr;
        if (Task && Task->TaskID == TaskID)
        {
            return static_cast<ETaskStatus>(Task->TaskIntStatus);
        }
    }
    return ETaskStatus::Inactive;
}

void UQuestManager::GetTaskList(const FString& PlayerStringID, bool IgnorePlayerFilter, bool ActiveOnly, TArray<FTaskItemData>& OutList) {
    OutList.Reset();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()))
    {
        return;
    }
    for (const TPair<FGuid, FTaskItemData>& Entry : TaskList)
    {
        const FTaskItemData& Task = Entry.Value;
        if ((IgnorePlayerFilter || IsTaskVisibleTo(Task, PlayerStringID)) &&
            (!ActiveOnly || Task.TaskIntStatus == static_cast<int32>(ETaskStatus::Active)))
        {
            OutList.Add(Task);
        }
    }
}

void UQuestManager::GetTaskHistory(FName TaskID, bool& WasAdded, bool& WasFinished) {
    const ETaskStatus Status = GetTaskStatus(FString(), TaskID);
    WasAdded = Status != ETaskStatus::Inactive;
    WasFinished = Status == ETaskStatus::Completed || Status == ETaskStatus::Failed;
}

FTaskItemData UQuestManager::GetClientTaskData(FGuid ClientGuid) {
    if (PieOrdinaryCraft::IsEnabled(GetOwner()) && ClientGuid.IsValid())
    {
        const FGuid* TaskGuid = TaskClientMap.Find(ClientGuid);
        const FTaskItemData* Task = TaskGuid ? TaskList.Find(*TaskGuid) : nullptr;
        if (Task && Task->ClientGuid == ClientGuid &&
            Task->TaskIntStatus == static_cast<int32>(ETaskStatus::Active))
        {
            return *Task;
        }
    }
    return FTaskItemData{};
}

bool UQuestManager::CheckTaskWasAdded(FName TaskID, const FString& PlayerNetID) {
    return GetTaskStatus(PlayerNetID, TaskID) != ETaskStatus::Inactive;
}

bool UQuestManager::CheckPlayerHasTask(const FString& PlayerNetID, FName TaskID) {
    return GetTaskStatus(PlayerNetID, TaskID) == ETaskStatus::Active;
}

bool UQuestManager::ChangeTaskStatusByName(FName TaskID, const FString& PlayerNetID, ETaskStatus NewStatus) {
    const FGuid* Guid = TaskNameMap.Find(TaskID);
    return Guid && ChangeTaskStatus(*Guid, PlayerNetID, NewStatus);
}

bool UQuestManager::ChangeTaskStatus(FGuid TaskGuid, const FString& PlayerNetID, ETaskStatus NewStatus) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !PlayerNetID.IsEmpty() ||
        NewStatus != ETaskStatus::Completed)
    {
        return false;
    }

    FTaskItemData* Task = TaskList.Find(TaskGuid);
    if (!Task || Task->TaskIntStatus != static_cast<int32>(ETaskStatus::Active) ||
        TaskNameMap.FindRef(Task->TaskID) != TaskGuid)
    {
        return false;
    }

    Task->TaskIntStatus = static_cast<int32>(NewStatus);
    TaskStatusChanged(TaskGuid, *Task);
    TaskListUpdated();
    return true;
}

bool UQuestManager::ChangeClientTaskStatus(FGuid ClientGuid, const FString& PlayerNetID, ETaskStatus NewStatus) {
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !ClientGuid.IsValid() || !PlayerNetID.IsEmpty() ||
        NewStatus != ETaskStatus::Completed)
    {
        return false;
    }
    const FGuid TaskGuid = TaskClientMap.FindRef(ClientGuid);
    FTaskItemData* Task = TaskList.Find(TaskGuid);
    if (!Task || Task->ClientGuid != ClientGuid || Task->TaskIntStatus != static_cast<int32>(ETaskStatus::Active))
    {
        return false;
    }

    Task->TaskIntStatus = static_cast<int32>(NewStatus);
    TaskClientMap.Remove(ClientGuid);
    TaskStatusChanged(TaskGuid, *Task);
    TaskListUpdated();
    return true;
}


