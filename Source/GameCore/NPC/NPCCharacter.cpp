#include "NPC/NPCCharacter.h"

#include "Quest/QuestComponent.h"

ANPCCharacter::ANPCCharacter()
{
	CombatFaction = ECombatFaction::NPC;
	CharacterConfigId = NpcId;
}

void ANPCCharacter::Interact(AActor* Interactor)
{
	if (!Interactor)
	{
		return;
	}

	UQuestComponent* QuestComponent = Interactor->FindComponentByClass<UQuestComponent>();
	if (!QuestComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RPG] %s interacted with %s but has no QuestComponent"), *GetNameSafe(Interactor), *GetNameSafe(this));
		return;
	}

	const EQuestState State = QuestComponent->GetQuestState(OfferedQuestId);
	if (State == EQuestState::NotAccepted)
	{
		QuestComponent->AcceptQuest(OfferedQuestId);
		UE_LOG(LogTemp, Log, TEXT("[RPG] NPC %s offered quest %s"), *NpcId, *OfferedQuestId);
	}
	else if (State == EQuestState::ReadyToTurnIn)
	{
		QuestComponent->CompleteQuest(OfferedQuestId);
		UE_LOG(LogTemp, Log, TEXT("[RPG] NPC %s completed quest %s"), *NpcId, *OfferedQuestId);
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] NPC %s dialogue placeholder. Quest %s state=%d"), *NpcId, *OfferedQuestId, static_cast<int32>(State));
	}
}
