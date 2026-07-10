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
	if (bAuthoritativeEquipmentActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] EquipItem must be sent as a server command while authoritative equipment is active."));
		return false;
	}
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
	if (bAuthoritativeEquipmentActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] UnequipSlot must be sent as a server command while authoritative equipment is active."));
		return false;
	}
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
	bAuthoritativeEquipmentActive = false;
	AuthoritativeEquipment.Reset();
	AuthoritativeItemInstances.Reset();
	EquippedItems = NewEquippedItems;
	ApplyEquipmentBonuses();
	OnEquipmentChanged.Broadcast();
}

void UEquipmentComponent::ApplyAuthoritativeEquipment(
	const TArray<FMMOClientEquippedItem>& NewEquipment,
	const TArray<FMMOClientItemInstance>& ItemInstances)
{
	AuthoritativeEquipment = NewEquipment;
	AuthoritativeItemInstances = ItemInstances;
	bAuthoritativeEquipmentActive = true;

	EquippedItems.Reset();
	for (const FMMOClientEquippedItem& Equipped : AuthoritativeEquipment)
	{
		EEquipmentSlot LegacySlot;
		bool bMapped = true;
		switch (Equipped.Slot)
		{
		case EMMOClientEquipmentSlot::MainHand: LegacySlot = EEquipmentSlot::Weapon; break;
		case EMMOClientEquipmentSlot::Head: LegacySlot = EEquipmentSlot::Head; break;
		case EMMOClientEquipmentSlot::Chest: LegacySlot = EEquipmentSlot::Chest; break;
		case EMMOClientEquipmentSlot::Hands: LegacySlot = EEquipmentSlot::Hands; break;
		case EMMOClientEquipmentSlot::Legs: LegacySlot = EEquipmentSlot::Legs; break;
		case EMMOClientEquipmentSlot::Feet: LegacySlot = EEquipmentSlot::Feet; break;
		case EMMOClientEquipmentSlot::Neck: LegacySlot = EEquipmentSlot::Accessory; break;
		default: bMapped = false; break;
		}
		if (bMapped)
		{
			EquippedItems.Add(LegacySlot, FString::Printf(TEXT("%lld"), Equipped.ItemDefinitionId));
		}
	}
	ApplyAuthoritativeEquipmentBonuses();
	OnEquipmentChanged.Broadcast();
}

void UEquipmentComponent::ClearAuthoritativeEquipment()
{
	if (!bAuthoritativeEquipmentActive && AuthoritativeEquipment.IsEmpty()) return;
	bAuthoritativeEquipmentActive = false;
	AuthoritativeEquipment.Reset();
	AuthoritativeItemInstances.Reset();
	EquippedItems.Reset();
	if (UAttributeComponent* Attributes = GetOwner() ? GetOwner()->FindComponentByClass<UAttributeComponent>() : nullptr)
	{
		Attributes->SetAuthoritativeEquipmentBonuses(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	}
	OnEquipmentChanged.Broadcast();
}

void UEquipmentComponent::ApplyEquipmentBonuses()
{
	if (bAuthoritativeEquipmentActive)
	{
		ApplyAuthoritativeEquipmentBonuses();
		return;
	}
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

void UEquipmentComponent::ApplyAuthoritativeEquipmentBonuses()
{
	UAttributeComponent* Attributes = GetOwner() ? GetOwner()->FindComponentByClass<UAttributeComponent>() : nullptr;
	if (!Attributes) return;

	TMap<int64, const FMMOClientItemInstance*> ItemsById;
	for (const FMMOClientItemInstance& Item : AuthoritativeItemInstances)
	{
		ItemsById.Add(Item.InstanceId, &Item);
	}

	float HealthBonus = 0.0f;
	float ManaBonus = 0.0f;
	float AttackBonus = 0.0f;
	float DefenseBonus = 0.0f;
	float MoveSpeedBonus = 0.0f;
	auto AccumulateModifier = [&](const FMMOClientItemModifier& Modifier)
	{
		// The compatibility AttributeComponent can represent flat bonuses only.
		// Exact operations remain preserved in the MMO client state view.
		if (Modifier.Operation != EMMOClientModifierOperation::AddFlat) return;
		const float Value = static_cast<float>(Modifier.Value);
		switch (Modifier.Attribute)
		{
		case EMMOClientAttributeType::MaxHealth: HealthBonus += Value; break;
		case EMMOClientAttributeType::MaxMana: ManaBonus += Value; break;
		case EMMOClientAttributeType::PhysicalAttack:
		case EMMOClientAttributeType::SpellPower: AttackBonus += Value; break;
		case EMMOClientAttributeType::Armor:
		case EMMOClientAttributeType::MagicResistance: DefenseBonus += Value; break;
		case EMMOClientAttributeType::MoveSpeed: MoveSpeedBonus += Value; break;
		default: break;
		}
	};

	for (const FMMOClientEquippedItem& Equipped : AuthoritativeEquipment)
	{
		const FMMOClientItemInstance* const* Item = ItemsById.Find(Equipped.ItemInstanceId);
		if (!Item) continue;
		for (const FMMOClientItemModifier& Modifier : (*Item)->RolledModifiers) AccumulateModifier(Modifier);
		for (const FMMOClientItemAffix& Affix : (*Item)->Affixes)
		{
			for (const FMMOClientItemModifier& Modifier : Affix.RolledModifiers) AccumulateModifier(Modifier);
		}
	}
	Attributes->SetAuthoritativeEquipmentBonuses(HealthBonus, ManaBonus, AttackBonus, DefenseBonus, MoveSpeedBonus);
}
