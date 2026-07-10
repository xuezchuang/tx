#include "Quest/QuestComponent.h"

#include "Attributes/AttributeComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Inventory/InventoryComponent.h"

UQuestComponent::UQuestComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UQuestComponent::AcceptQuest(const FString& QuestId)
{
	if (bAuthoritativeQuestJournalActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] AcceptQuest must be sent as server intent while the authoritative journal is active."));
		return false;
	}
	if (QuestId.IsEmpty() || ActiveQuests.Contains(QuestId))
	{
		return false;
	}

	const UWorld* World = GetWorld();
	const UConfigManager* ConfigManager = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const FQuestConfigRow* QuestConfig = ConfigManager ? ConfigManager->GetQuestConfig(QuestId) : nullptr;
	if (!QuestConfig)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RPG] Quest config not found: %s"), *QuestId);
		return false;
	}

	FQuestProgressSave Progress;
	Progress.QuestId = QuestId;
	Progress.State = EQuestState::Accepted;
	Progress.CurrentCount = 0;
	ActiveQuests.Add(QuestId, Progress);
	OnQuestChanged.Broadcast();

	UE_LOG(LogTemp, Log, TEXT("[RPG] Accepted quest %s"), *QuestId);
	return true;
}

void UQuestComponent::NotifyMonsterKilled(const FString& MonsterId)
{
	if (bAuthoritativeQuestJournalActive)
	{
		return;
	}
	if (MonsterId.IsEmpty())
	{
		return;
	}

	const UWorld* World = GetWorld();
	const UConfigManager* ConfigManager = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	if (!ConfigManager)
	{
		return;
	}

	bool bChanged = false;
	for (TPair<FString, FQuestProgressSave>& Pair : ActiveQuests)
	{
		FQuestProgressSave& Progress = Pair.Value;
		if (Progress.State != EQuestState::Accepted)
		{
			continue;
		}

		const FQuestConfigRow* QuestConfig = ConfigManager->GetQuestConfig(Progress.QuestId);
		if (!QuestConfig ||
			QuestConfig->QuestType != EQuestType::KillMonster ||
			QuestConfig->Objective.MonsterId != MonsterId)
		{
			continue;
		}

		Progress.CurrentCount += 1;
		if (Progress.CurrentCount >= QuestConfig->Objective.RequiredCount)
		{
			Progress.State = EQuestState::ReadyToTurnIn;
		}
		bChanged = true;

		UE_LOG(LogTemp, Log, TEXT("[RPG] Quest %s progress %d / %d"),
			*Progress.QuestId,
			Progress.CurrentCount,
			QuestConfig->Objective.RequiredCount);
	}

	if (bChanged)
	{
		OnQuestChanged.Broadcast();
	}
}

bool UQuestComponent::CompleteQuest(const FString& QuestId)
{
	if (bAuthoritativeQuestJournalActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] CompleteQuest must be sent as server intent while the authoritative journal is active."));
		return false;
	}
	FQuestProgressSave* Progress = ActiveQuests.Find(QuestId);
	if (!Progress || Progress->State != EQuestState::ReadyToTurnIn)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	const UConfigManager* ConfigManager = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const FQuestConfigRow* QuestConfig = ConfigManager ? ConfigManager->GetQuestConfig(QuestId) : nullptr;
	if (!QuestConfig)
	{
		return false;
	}

	if (UAttributeComponent* Attributes = GetOwner() ? GetOwner()->FindComponentByClass<UAttributeComponent>() : nullptr)
	{
		Attributes->AddExperience(QuestConfig->Reward.Experience);
	}

	if (UInventoryComponent* Inventory = GetOwner() ? GetOwner()->FindComponentByClass<UInventoryComponent>() : nullptr)
	{
		for (int32 Index = 0; Index < QuestConfig->Reward.ItemIds.Num(); ++Index)
		{
			const int32 Count = QuestConfig->Reward.ItemCounts.IsValidIndex(Index) ? QuestConfig->Reward.ItemCounts[Index] : 1;
			Inventory->AddItem(QuestConfig->Reward.ItemIds[Index], Count);
		}
	}

	Progress->State = EQuestState::Completed;
	OnQuestChanged.Broadcast();

	UE_LOG(LogTemp, Log, TEXT("[RPG] Completed quest %s"), *QuestId);
	return true;
}

EQuestState UQuestComponent::GetQuestState(const FString& QuestId) const
{
	const FQuestProgressSave* Progress = ActiveQuests.Find(QuestId);
	return Progress ? Progress->State : EQuestState::NotAccepted;
}

TArray<FQuestProgressSave> UQuestComponent::GetQuestProgressArray() const
{
	TArray<FQuestProgressSave> Result;
	ActiveQuests.GenerateValueArray(Result);
	return Result;
}

void UQuestComponent::SetQuestProgressArray(const TArray<FQuestProgressSave>& ProgressArray)
{
	bAuthoritativeQuestJournalActive = false;
	AuthoritativeQuestJournal = FMMOClientQuestJournal{};
	ActiveQuests.Reset();
	for (const FQuestProgressSave& Progress : ProgressArray)
	{
		if (!Progress.QuestId.IsEmpty())
		{
			ActiveQuests.Add(Progress.QuestId, Progress);
		}
	}
	OnQuestChanged.Broadcast();
}

void UQuestComponent::ApplyAuthoritativeQuestJournal(const FMMOClientQuestJournal& NewJournal)
{
	AuthoritativeQuestJournal = NewJournal;
	bAuthoritativeQuestJournalActive = true;
	OnQuestChanged.Broadcast();
}

void UQuestComponent::ClearAuthoritativeQuestJournal()
{
	if (!bAuthoritativeQuestJournalActive) return;
	bAuthoritativeQuestJournalActive = false;
	AuthoritativeQuestJournal = FMMOClientQuestJournal{};
	OnQuestChanged.Broadcast();
}

bool UQuestComponent::FindAuthoritativeQuest(const int64 QuestId, FMMOClientQuestState& OutQuest) const
{
	OutQuest = FMMOClientQuestState{};
	for (const FMMOClientQuestState& Quest : AuthoritativeQuestJournal.ActiveQuests)
	{
		if (Quest.QuestId == QuestId)
		{
			OutQuest = Quest;
			return true;
		}
	}
	return false;
}
