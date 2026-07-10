#include "Save/SaveGameManager.h"

#include "Attributes/AttributeComponent.h"
#include "Equipment/EquipmentComponent.h"
#include "Inventory/InventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Quest/QuestComponent.h"
#include "Save/RPGSaveGame.h"

namespace
{
	bool HasAuthoritativeMMOState(const AActor* PlayerActor)
	{
		if (!PlayerActor) return false;
		const UAttributeComponent* Attributes = PlayerActor->FindComponentByClass<UAttributeComponent>();
		const UInventoryComponent* Inventory = PlayerActor->FindComponentByClass<UInventoryComponent>();
		const UEquipmentComponent* Equipment = PlayerActor->FindComponentByClass<UEquipmentComponent>();
		const UQuestComponent* Quests = PlayerActor->FindComponentByClass<UQuestComponent>();
		return (Attributes && Attributes->IsAuthoritativeProgressionActive())
			|| (Inventory && Inventory->IsAuthoritativeInventoryActive())
			|| (Equipment && Equipment->IsAuthoritativeEquipmentActive())
			|| (Quests && Quests->IsAuthoritativeQuestJournalActive());
	}
}

bool USaveGameManager::SavePlayer(AActor* PlayerActor)
{
	if (!PlayerActor)
	{
		return false;
	}
	if (HasAuthoritativeMMOState(PlayerActor))
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Local SaveGame is disabled for an authoritative online character."));
		return false;
	}

	URPGSaveGame* SaveGame = Cast<URPGSaveGame>(UGameplayStatics::CreateSaveGameObject(URPGSaveGame::StaticClass()));
	if (!SaveGame)
	{
		return false;
	}

	SaveGame->PlayerData = BuildSaveData(PlayerActor);
	const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveGame, SaveSlotName, UserIndex);
	UE_LOG(LogTemp, Log, TEXT("[RPG] SavePlayer result=%d slot=%s"), bSaved ? 1 : 0, *SaveSlotName);
	return bSaved;
}

bool USaveGameManager::LoadPlayer(AActor* PlayerActor)
{
	if (!PlayerActor || !HasSave())
	{
		return false;
	}
	if (HasAuthoritativeMMOState(PlayerActor))
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Local SaveGame cannot overwrite an authoritative online character."));
		return false;
	}

	URPGSaveGame* SaveGame = Cast<URPGSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName, UserIndex));
	if (!SaveGame)
	{
		return false;
	}

	ApplySaveData(PlayerActor, SaveGame->PlayerData);
	UE_LOG(LogTemp, Log, TEXT("[RPG] Loaded player save from slot=%s"), *SaveSlotName);
	return true;
}

bool USaveGameManager::DeleteSave()
{
	if (!HasSave())
	{
		return true;
	}

	const bool bDeleted = UGameplayStatics::DeleteGameInSlot(SaveSlotName, UserIndex);
	UE_LOG(LogTemp, Log, TEXT("[RPG] DeleteSave result=%d slot=%s"), bDeleted ? 1 : 0, *SaveSlotName);
	return bDeleted;
}

bool USaveGameManager::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(SaveSlotName, UserIndex);
}

FPlayerSaveData USaveGameManager::BuildSaveData(AActor* PlayerActor) const
{
	FPlayerSaveData SaveData;
	if (!PlayerActor)
	{
		return SaveData;
	}

	SaveData.Location = PlayerActor->GetActorLocation();
	SaveData.Rotation = PlayerActor->GetActorRotation();

	if (const UAttributeComponent* Attributes = PlayerActor->FindComponentByClass<UAttributeComponent>())
	{
		SaveData.Attributes = Attributes->MakeSnapshot();
	}

	if (const UInventoryComponent* Inventory = PlayerActor->FindComponentByClass<UInventoryComponent>())
	{
		SaveData.InventoryItems = Inventory->GetItems();
	}

	if (const UEquipmentComponent* Equipment = PlayerActor->FindComponentByClass<UEquipmentComponent>())
	{
		for (const TPair<EEquipmentSlot, FString>& Pair : Equipment->GetEquippedItems())
		{
			FEquipmentSlotSave SlotSave;
			SlotSave.Slot = Pair.Key;
			SlotSave.ItemId = Pair.Value;
			SaveData.EquippedItems.Add(SlotSave);
		}
	}

	if (const UQuestComponent* Quest = PlayerActor->FindComponentByClass<UQuestComponent>())
	{
		SaveData.QuestProgress = Quest->GetQuestProgressArray();
	}

	return SaveData;
}

void USaveGameManager::ApplySaveData(AActor* PlayerActor, const FPlayerSaveData& SaveData) const
{
	if (!PlayerActor)
	{
		return;
	}
	if (HasAuthoritativeMMOState(PlayerActor))
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Ignored local save data for an authoritative online character."));
		return;
	}

	PlayerActor->SetActorLocationAndRotation(SaveData.Location, SaveData.Rotation, false, nullptr, ETeleportType::TeleportPhysics);

	if (UAttributeComponent* Attributes = PlayerActor->FindComponentByClass<UAttributeComponent>())
	{
		Attributes->ApplySnapshot(SaveData.Attributes);
	}

	if (UInventoryComponent* Inventory = PlayerActor->FindComponentByClass<UInventoryComponent>())
	{
		Inventory->SetItems(SaveData.InventoryItems);
	}

	if (UEquipmentComponent* Equipment = PlayerActor->FindComponentByClass<UEquipmentComponent>())
	{
		TMap<EEquipmentSlot, FString> EquippedMap;
		for (const FEquipmentSlotSave& SlotSave : SaveData.EquippedItems)
		{
			if (!SlotSave.ItemId.IsEmpty())
			{
				EquippedMap.Add(SlotSave.Slot, SlotSave.ItemId);
			}
		}
		Equipment->SetEquippedItems(EquippedMap);
	}

	if (UQuestComponent* Quest = PlayerActor->FindComponentByClass<UQuestComponent>())
	{
		Quest->SetQuestProgressArray(SaveData.QuestProgress);
	}
}
