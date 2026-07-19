#include "MMO/MMOClientStateSubsystem.h"

#include "MMO/Domain/MmoWireProtocol.h"
#include "Misc/StringBuilder.h"
#include "Containers/StringConv.h"

#include <algorithm>
#include <limits>

DEFINE_LOG_CATEGORY_STATIC(LogMMOClientState, Log, All);

namespace
{
	bool ToClientStateInt64(const std::uint64_t Value, int64& OutValue)
	{
		if (Value > static_cast<std::uint64_t>(MAX_int64)) return false;
		OutValue = static_cast<int64>(Value);
		return true;
	}

	bool ToInt32(const std::uint32_t Value, int32& OutValue)
	{
		if (Value > static_cast<std::uint32_t>(MAX_int32)) return false;
		OutValue = static_cast<int32>(Value);
		return true;
	}

	FString FromUtf8(const std::string& Value)
	{
		if (Value.empty()) return {};
		const FUTF8ToTCHAR Converted(Value.data(), static_cast<int32>(Value.size()));
		return FString(Converted.Length(), Converted.Get());
	}

	bool IsRevisionRegression(const std::uint64_t Current, const std::uint64_t Incoming)
	{
		return Current != 0 && Incoming != 0 && Incoming < Current;
	}

	FMMOClientItemModifier ToClientModifier(const mmo::RolledItemModifierState& Modifier)
	{
		FMMOClientItemModifier Result;
		Result.Attribute = static_cast<EMMOClientAttributeType>(Modifier.attribute);
		Result.Operation = static_cast<EMMOClientModifierOperation>(Modifier.operation);
		Result.Value = Modifier.value;
		return Result;
	}
}

void UMMOClientStateSubsystem::Deinitialize()
{
	ClearAuthoritativeState();
	Super::Deinitialize();
}

bool UMMOClientStateSubsystem::ApplyCharacterBootstrap(
	const mmo::CharacterBootstrapResult& Result,
	FString& OutError)
{
	if (!Result.succeeded())
	{
		return Reject(FString::Printf(TEXT("bootstrap_failed:%s"), *FromUtf8(Result.reason_key)), OutError);
	}

	const mmo::CharacterBootstrapSnapshot& Incoming = *Result.snapshot;
	if (Snapshot && Snapshot->character_id == Incoming.character_id)
	{
		if (IsRevisionRegression(Snapshot->character_revision, Incoming.character_revision)
			|| IsRevisionRegression(Snapshot->item_registry.revision, Incoming.item_registry.revision)
			|| IsRevisionRegression(Snapshot->inventory.revision, Incoming.inventory.revision)
			|| IsRevisionRegression(Snapshot->equipment.revision, Incoming.equipment.revision))
		{
			return Reject(TEXT("bootstrap_revision_regressed"), OutError);
		}
	}

	FMMOClientCharacterStateView NewView;
	if (!BuildStateView(Incoming, NewView, OutError))
	{
		OnStateRejected.Broadcast(OutError);
		return false;
	}

	Snapshot = Incoming;
	StateView = MoveTemp(NewView);
	RebuildIndices();
	OutError.Reset();
	OnStateChanged.Broadcast();
	UE_LOG(LogMMOClientState, Display,
		TEXT("Applied MMO bootstrap for character %lld: %d items, %d containers, %d equipped."),
		StateView.Character.CharacterId,
		StateView.ItemInstances.Num(),
		StateView.InventoryContainers.Num(),
		StateView.EquippedItems.Num());
	return true;
}

bool UMMOClientStateSubsystem::ApplyEquipItemResult(
	const mmo::EquipItemResult& Result,
	FString& OutError)
{
	if (!Result.succeeded())
	{
		OutError = FString::Printf(TEXT("equip_failed:%s"), *FromUtf8(Result.reason_key));
		return false;
	}
	if (!Snapshot)
	{
		return Reject(TEXT("equip_without_bootstrap"), OutError);
	}
	if (!Result.equipped_item_instance_id.isValid()
		|| !Result.source_container_id.isValid()
		|| Result.equipped_slot == mmo::EquipmentSlot::None)
	{
		return Reject(TEXT("equip_result_identity_invalid"), OutError);
	}
	if (IsRevisionRegression(Snapshot->character_revision, Result.character_revision)
		|| IsRevisionRegression(Snapshot->item_registry.revision, Result.item_registry_revision)
		|| IsRevisionRegression(Snapshot->inventory.revision, Result.inventory_revision)
		|| IsRevisionRegression(Snapshot->equipment.revision, Result.equipment_revision))
	{
		return Reject(TEXT("equip_result_revision_regressed"), OutError);
	}

	mmo::CharacterBootstrapSnapshot Candidate = *Snapshot;
	auto Container = std::find_if(Candidate.inventory.containers.begin(), Candidate.inventory.containers.end(),
		[&](const mmo::CharacterInventoryContainerState& Value)
		{
			return Value.container_id == Result.source_container_id;
		});
	if (Container == Candidate.inventory.containers.end())
	{
		return Reject(TEXT("equip_source_container_missing"), OutError);
	}
	auto SourceSlot = std::find_if(Container->slots.begin(), Container->slots.end(),
		[&](const mmo::InventorySlotState& Value)
		{
			return Value.slot_index == Result.source_slot_index;
		});
	if (SourceSlot == Container->slots.end()
		|| SourceSlot->item_instance_id != Result.equipped_item_instance_id)
	{
		return Reject(TEXT("equip_source_slot_conflict"), OutError);
	}

	auto Equipped = std::find_if(Candidate.equipment.equipped_items.begin(), Candidate.equipment.equipped_items.end(),
		[&](const mmo::EquippedItemState& Value)
		{
			return Value.slot == Result.equipped_slot;
		});
	const mmo::ItemInstanceId CurrentEquipped = Equipped == Candidate.equipment.equipped_items.end()
		? mmo::ItemInstanceId{}
		: Equipped->item_instance_id;
	if (CurrentEquipped != Result.displaced_item_instance_id)
	{
		return Reject(TEXT("equip_displaced_item_conflict"), OutError);
	}

	if (Result.displaced_item_instance_id.isValid())
	{
		SourceSlot->item_instance_id = Result.displaced_item_instance_id;
	}
	else
	{
		Container->slots.erase(SourceSlot);
	}
	if (Equipped == Candidate.equipment.equipped_items.end())
	{
		Candidate.equipment.equipped_items.push_back({
			Result.equipped_slot, Result.equipped_item_instance_id});
	}
	else
	{
		Equipped->item_instance_id = Result.equipped_item_instance_id;
	}

	Candidate.character_revision = Result.character_revision;
	Candidate.item_registry.revision = Result.item_registry_revision;
	Candidate.inventory.revision = Result.inventory_revision;
	Candidate.equipment.revision = Result.equipment_revision;
	Container->revision = Result.inventory_revision;
	if (!mmo::wire::ValidateBootstrapItemTopology(Candidate))
	{
		return Reject(TEXT("equip_result_topology_invalid"), OutError);
	}

	FMMOClientCharacterStateView NewView;
	if (!BuildStateView(Candidate, NewView, OutError))
	{
		OnStateRejected.Broadcast(OutError);
		return false;
	}
	Snapshot = MoveTemp(Candidate);
	StateView = MoveTemp(NewView);
	RebuildIndices();
	OutError.Reset();
	OnStateChanged.Broadcast();
	return true;
}

void UMMOClientStateSubsystem::ClearAuthoritativeState()
{
	const bool bHadState = Snapshot.has_value();
	Snapshot.reset();
	StateView = FMMOClientCharacterStateView{};
	ItemIndexByInstanceId.Reset();
	ContainerIndexById.Reset();
	EquipmentIndexBySlot.Reset();
	if (bHadState) OnStateChanged.Broadcast();
}

bool UMMOClientStateSubsystem::FindItemInstance(
	const int64 InstanceId,
	FMMOClientItemInstance& OutItem) const
{
	OutItem = FMMOClientItemInstance{};
	const int32* Index = ItemIndexByInstanceId.Find(InstanceId);
	if (!Index || !StateView.ItemInstances.IsValidIndex(*Index)) return false;
	OutItem = StateView.ItemInstances[*Index];
	return true;
}

bool UMMOClientStateSubsystem::FindInventoryContainer(
	const int64 ContainerId,
	FMMOClientInventoryContainer& OutContainer) const
{
	OutContainer = FMMOClientInventoryContainer{};
	const int32* Index = ContainerIndexById.Find(ContainerId);
	if (!Index || !StateView.InventoryContainers.IsValidIndex(*Index)) return false;
	OutContainer = StateView.InventoryContainers[*Index];
	return true;
}

bool UMMOClientStateSubsystem::FindInventorySlotByItem(
	const int64 InstanceId,
	FMMOClientInventorySlot& OutSlot,
	int64& OutContainerId) const
{
	OutSlot = FMMOClientInventorySlot{};
	OutContainerId = 0;
	for (const FMMOClientInventoryContainer& Container : StateView.InventoryContainers)
	{
		for (const FMMOClientInventorySlot& Slot : Container.Slots)
		{
			if (Slot.ItemInstanceId == InstanceId)
			{
				OutSlot = Slot;
				OutContainerId = Container.ContainerId;
				return true;
			}
		}
	}
	return false;
}

bool UMMOClientStateSubsystem::FindEquippedItem(
	const EMMOClientEquipmentSlot Slot,
	FMMOClientEquippedItem& OutItem) const
{
	OutItem = FMMOClientEquippedItem{};
	const int32* Index = EquipmentIndexBySlot.Find(static_cast<uint8>(Slot));
	if (!Index || !StateView.EquippedItems.IsValidIndex(*Index)) return false;
	OutItem = StateView.EquippedItems[*Index];
	return true;
}

bool UMMOClientStateSubsystem::BuildStateView(
	const mmo::CharacterBootstrapSnapshot& InSnapshot,
	FMMOClientCharacterStateView& OutView,
	FString& OutError) const
{
	if (InSnapshot.schema_version != mmo::CharacterBootstrapSchemaVersion
		|| !InSnapshot.account_id.isValid()
		|| !InSnapshot.character_id.isValid()
		|| !InSnapshot.entity_id.isValid()
		|| InSnapshot.item_registry.account_id != InSnapshot.account_id
		|| InSnapshot.inventory.character_id != InSnapshot.character_id
		|| InSnapshot.equipment.character_id != InSnapshot.character_id
		|| !mmo::wire::ValidateBootstrapItemTopology(InSnapshot))
	{
		OutError = TEXT("bootstrap_identity_or_topology_invalid");
		return false;
	}

	FMMOClientCharacterSummary& Summary = OutView.Character;
	if (!ToClientStateInt64(InSnapshot.account_id.value, Summary.AccountId)
		|| !ToClientStateInt64(InSnapshot.character_id.value, Summary.CharacterId)
		|| !ToClientStateInt64(InSnapshot.entity_id.value, Summary.EntityId)
		|| !ToInt32(InSnapshot.level, Summary.Level)
		|| !ToClientStateInt64(InSnapshot.experience, Summary.Experience)
		|| !ToClientStateInt64(InSnapshot.character_revision, Summary.CharacterRevision)
		|| !ToClientStateInt64(InSnapshot.item_registry.revision, Summary.ItemRegistryRevision)
		|| !ToClientStateInt64(InSnapshot.inventory.revision, Summary.InventoryRevision)
		|| !ToClientStateInt64(InSnapshot.equipment.revision, Summary.EquipmentRevision))
	{
		OutError = TEXT("bootstrap_value_out_of_client_range");
		return false;
	}
	Summary.CharacterName = FromUtf8(InSnapshot.character_name);
	Summary.Gold = InSnapshot.gold;
	Summary.Diamonds = InSnapshot.diamonds;

	TMap<uint64, const mmo::ItemInstance*> DomainItems;
	OutView.ItemInstances.Reserve(static_cast<int32>(InSnapshot.item_registry.instances.size()));
	for (const mmo::ItemInstance& Item : InSnapshot.item_registry.instances)
	{
		FMMOClientItemInstance ClientItem;
		if (!ToClientStateInt64(Item.instance_id.value, ClientItem.InstanceId)
			|| !ToClientStateInt64(Item.definition_id.value, ClientItem.DefinitionId)
			|| !ToClientStateInt64(Item.owner_account_id.value, ClientItem.OwnerAccountId)
			|| !ToClientStateInt64(Item.owner_character_id.value, ClientItem.OwnerCharacterId)
			|| !ToClientStateInt64(Item.bound_account_id.value, ClientItem.BoundAccountId)
			|| !ToClientStateInt64(Item.bound_character_id.value, ClientItem.BoundCharacterId)
			|| !ToInt32(Item.quantity, ClientItem.Quantity)
			|| !ToInt32(Item.durability.current, ClientItem.CurrentDurability)
			|| !ToInt32(Item.durability.maximum, ClientItem.MaximumDurability)
			|| !ToClientStateInt64(Item.revision, ClientItem.Revision))
		{
			OutError = TEXT("item_value_out_of_client_range");
			return false;
		}
		ClientItem.BindingState = static_cast<EMMOClientItemBindingState>(Item.binding_state);
		ClientItem.CraftedByName = FromUtf8(Item.crafted_by_name);
		ClientItem.CreatedAtMs = Item.created_at_ms;
		ClientItem.ExpiresAtMs = Item.expires_at_ms;
		for (const mmo::RolledItemModifierState& Modifier : Item.rolled_modifiers)
		{
			ClientItem.RolledModifiers.Add(ToClientModifier(Modifier));
		}
		for (const mmo::ItemAffixState& Affix : Item.affixes)
		{
			FMMOClientItemAffix ClientAffix;
			ClientAffix.AffixId = Affix.affix_id.value;
			ClientAffix.Tier = Affix.tier;
			for (const mmo::RolledItemModifierState& Modifier : Affix.rolled_modifiers)
			{
				ClientAffix.RolledModifiers.Add(ToClientModifier(Modifier));
			}
			ClientItem.Affixes.Add(MoveTemp(ClientAffix));
		}
		for (const mmo::SocketState& Socket : Item.sockets)
		{
			FMMOClientItemSocket ClientSocket;
			ClientSocket.Index = Socket.index;
			ClientSocket.Color = static_cast<EMMOClientSocketColor>(Socket.color);
			ClientSocket.bUnlocked = Socket.unlocked;
			if (!ToClientStateInt64(Socket.inserted_gem_instance_id.value, ClientSocket.InsertedGemInstanceId))
			{
				OutError = TEXT("socket_item_id_out_of_client_range");
				return false;
			}
			ClientItem.Sockets.Add(ClientSocket);
		}
		for (const mmo::EmbeddedGemStackState& Gem : Item.embedded_gems)
		{
			FMMOClientEmbeddedGemStack ClientGem;
			ClientGem.Color = static_cast<EMMOClientSocketColor>(Gem.color);
			ClientGem.Count = Gem.count;
			ClientItem.EmbeddedGems.Add(ClientGem);
		}
		DomainItems.Add(Item.instance_id.value, &Item);
		OutView.ItemInstances.Add(MoveTemp(ClientItem));
	}

	OutView.InventoryContainers.Reserve(static_cast<int32>(InSnapshot.inventory.containers.size()));
	for (const mmo::CharacterInventoryContainerState& Container : InSnapshot.inventory.containers)
	{
		FMMOClientInventoryContainer ClientContainer;
		if (!ToClientStateInt64(Container.container_id.value, ClientContainer.ContainerId)
			|| !ToClientStateInt64(Container.backing_item_instance_id.value, ClientContainer.BackingItemInstanceId)
			|| !ToClientStateInt64(Container.revision, ClientContainer.Revision))
		{
			OutError = TEXT("container_value_out_of_client_range");
			return false;
		}
		ClientContainer.Kind = static_cast<EMMOClientInventoryContainerKind>(Container.kind);
		ClientContainer.Capacity = Container.capacity;
		ClientContainer.Slots.Reserve(static_cast<int32>(Container.slots.size()));
		for (const mmo::InventorySlotState& Slot : Container.slots)
		{
			const mmo::ItemInstance* const* Item = DomainItems.Find(Slot.item_instance_id.value);
			if (!Item)
			{
				OutError = TEXT("inventory_item_lookup_failed");
				return false;
			}
			FMMOClientInventorySlot ClientSlot;
			ClientSlot.SlotIndex = Slot.slot_index;
			if (!ToClientStateInt64(Slot.item_instance_id.value, ClientSlot.ItemInstanceId)
				|| !ToClientStateInt64((*Item)->definition_id.value, ClientSlot.ItemDefinitionId)
				|| !ToInt32((*Item)->quantity, ClientSlot.Quantity))
			{
				OutError = TEXT("inventory_slot_value_out_of_client_range");
				return false;
			}
			ClientContainer.Slots.Add(ClientSlot);
		}
		OutView.InventoryContainers.Add(MoveTemp(ClientContainer));
	}

	OutView.EquippedItems.Reserve(static_cast<int32>(InSnapshot.equipment.equipped_items.size()));
	for (const mmo::EquippedItemState& Equipped : InSnapshot.equipment.equipped_items)
	{
		const mmo::ItemInstance* const* Item = DomainItems.Find(Equipped.item_instance_id.value);
		if (!Item)
		{
			OutError = TEXT("equipped_item_lookup_failed");
			return false;
		}
		FMMOClientEquippedItem ClientEquipped;
		ClientEquipped.Slot = static_cast<EMMOClientEquipmentSlot>(Equipped.slot);
		if (!ToClientStateInt64(Equipped.item_instance_id.value, ClientEquipped.ItemInstanceId)
			|| !ToClientStateInt64((*Item)->definition_id.value, ClientEquipped.ItemDefinitionId))
		{
			OutError = TEXT("equipped_item_value_out_of_client_range");
			return false;
		}
		OutView.EquippedItems.Add(ClientEquipped);
	}
	return true;
}

bool UMMOClientStateSubsystem::Reject(const FString& Reason, FString& OutError)
{
	OutError = Reason;
	OnStateRejected.Broadcast(Reason);
	UE_LOG(LogMMOClientState, Warning, TEXT("Rejected MMO client state update: %s"), *Reason);
	return false;
}

void UMMOClientStateSubsystem::RebuildIndices()
{
	ItemIndexByInstanceId.Reset();
	for (int32 Index = 0; Index < StateView.ItemInstances.Num(); ++Index)
	{
		ItemIndexByInstanceId.Add(StateView.ItemInstances[Index].InstanceId, Index);
	}
	ContainerIndexById.Reset();
	for (int32 Index = 0; Index < StateView.InventoryContainers.Num(); ++Index)
	{
		ContainerIndexById.Add(StateView.InventoryContainers[Index].ContainerId, Index);
	}
	EquipmentIndexBySlot.Reset();
	for (int32 Index = 0; Index < StateView.EquippedItems.Num(); ++Index)
	{
		EquipmentIndexBySlot.Add(static_cast<uint8>(StateView.EquippedItems[Index].Slot), Index);
	}
}
