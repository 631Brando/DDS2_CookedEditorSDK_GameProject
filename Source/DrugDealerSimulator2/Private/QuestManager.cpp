#include "QuestManager.h"
#include "PieOrdinaryCraft.h"
#include "TaskData.h"

UQuestManager::UQuestManager(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer) {
    this->TaskDatabase = NULL;
}



void UQuestManager::ShareTaskToPlayer(FGuid TaskGuid, bool Everyone, const FString& PlayerNetID) {
}

void UQuestManager::RegisterNewTask(FName TaskID, FGuid AssignedClient, const FString& AssignedPlayers, FText NameOverride, FText DescOverride, bool& Success, FGuid& NewGuid) {
    Success = false;
    NewGuid.Invalidate();
    if (!PieOrdinaryCraft::IsEnabled(GetOwner()) || !TaskDatabase || TaskID.IsNone() ||
        AssignedClient.IsValid() || !AssignedPlayers.IsEmpty() || TaskNameMap.Contains(TaskID))
    {
        return;
    }

    const FTaskData* Definition = TaskDatabase->FindRow<FTaskData>(TaskID, TEXT("PIE task registration"), false);
    if (!Definition || Definition->SharingPolicy != ETaskSharePolicy::CartelTask ||
        !Definition->OneTimeTask || Definition->RequiredMoney != 0 || !Definition->RequiredItems.IsEmpty())
    {
        return;
    }

    FTaskItemData Task;
    Task.TaskID = TaskID;
    Task.TaskIntStatus = static_cast<int32>(ETaskStatus::Active);
    Task.TaskNameOverride = MoveTemp(NameOverride);
    Task.TaskDescOverride = MoveTemp(DescOverride);
    NewGuid = FGuid::NewGuid();
    TaskList.Add(NewGuid, MoveTemp(Task));
    TaskNameMap.Add(TaskID, NewGuid);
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
}

void UQuestManager::GetTaskHistory(FName TaskID, bool& WasAdded, bool& WasFinished) {
}

FTaskItemData UQuestManager::GetClientTaskData(FGuid ClientGuid) {
    return FTaskItemData{};
}

bool UQuestManager::CheckTaskWasAdded(FName TaskID, const FString& PlayerNetID) {
    return false;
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
    return false;
}


