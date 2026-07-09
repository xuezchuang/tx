#include "Equipment/EquipmentComponent.h"

#include "Attributes/AttributeComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Inventory/InventoryComponent.h"

UEquipmentComponent::UEquipmentComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UEquipmentComponent::EquipItem(const FString& ItemId, UInventoryComponent* Inventory)
{
	if (!Inventory || Inventory->GetItemCount(ItemId) <= 0)
	{
		return false;
	}

	UWorld* World = GetWorld();
	UConfigManager* ConfigManager = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const FEquipmentConfigRow* EquipmentConfig = ConfigManager ? ConfigManager->GetEquipmentConfigByItemId(ItemId) : nullptr;
	if (!EquipmentConfig)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RPG] Equipment config not found for item: %s"), *ItemId);
		return false;
	}

	if (!Inventory->RemoveItem(ItemId, 1))
	{
		return false;
	}

	if (FString* ExistingItem = EquippedItems.Find(EquipmentConfig->Slot))
	{
		Inventory->AddItem(*ExistingItem, 1);
	}

	EquippedItems.Add(EquipmentConfig->Slot, ItemId);
	ApplyEquipmentBonuses();
	OnEquipmentChanged.Broadcast();

	UE_LOG(LogTemp, Log, TEXT("[RPG] Equipped %s on %s"), *ItemId, *GetNameSafe(GetOwner()));
	return true;
}

bool UEquipmentComponent::UnequipSlot(EEquipmentSlot Slot, UInventoryComponent* Inventory)
{
	if (!Inventory)
	{
		return false;
	}

	FString ExistingItem;
	if (!EquippedItems.RemoveAndCopyValue(Slot, ExistingItem))
	{
		return false;
	}

	Inventory->AddItem(ExistingItem, 1);
	ApplyEquipmentBonuses();
	OnEquipmentChanged.Broadcast();

	UE_LOG(LogTemp, Log, TEXT("[RPG] Unequipped %s from %s"), *ExistingItem, *GetNameSafe(GetOwner()));
	return true;
}

FString UEquipmentComponent::GetEquippedItemId(EEquipmentSlot Slot) const
{
	const FString* ItemId = EquippedItems.Find(Slot);
	return ItemId ? *ItemId : FString();
}

void UEquipmentComponent::SetEquippedItems(const TMap<EEquipmentSlot, FString>& NewEquippedItems)
{
	EquippedItems = NewEquippedItems;
	ApplyEquipmentBonuses();
	OnEquipmentChanged.Broadcast();
}

void UEquipmentComponent::ApplyEquipmentBonuses()
{
	const UWorld* World = GetWorld();
	const UConfigManager* ConfigManager = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	UAttributeComponent* Attributes = GetOwner() ? GetOwner()->FindComponentByClass<UAttributeComponent>() : nullptr;
	if (!ConfigManager || !Attributes)
	{
		return;
	}

	float HealthBonus = 0.0f;
	float ManaBonus = 0.0f;
	float AttackBonus = 0.0f;
	float DefenseBonus = 0.0f;
	float MoveSpeedBonus = 0.0f;

	for (const TPair<EEquipmentSlot, FString>& Pair : EquippedItems)
	{
		const FEquipmentConfigRow* EquipmentConfig = ConfigManager->GetEquipmentConfigByItemId(Pair.Value);
		if (!EquipmentConfig)
		{
			continue;
		}

		HealthBonus += EquipmentConfig->HealthBonus;
		ManaBonus += EquipmentConfig->ManaBonus;
		AttackBonus += EquipmentConfig->AttackBonus;
		DefenseBonus += EquipmentConfig->DefenseBonus;
		MoveSpeedBonus += EquipmentConfig->MoveSpeedBonus;
	}

	Attributes->SetEquipmentBonuses(HealthBonus, ManaBonus, AttackBonus, DefenseBonus, MoveSpeedBonus);
}
