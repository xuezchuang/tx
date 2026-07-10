#pragma once

// Pure authoritative item mutations. Network and persistence adapters call
// these rules only after attaching an authenticated command context.

#include "CharacterTypes.h"
#include "ItemTypes.h"
#include "ServerCommandTypes.h"

#include <algorithm>

namespace mmo
{
	inline ItemCommandResult ApplyEquipItem(
		const AuthenticatedCommand<EquipItemCommand>& authenticated_command,
		CharacterState& character,
		const ItemDefinition& definition,
		ItemInstanceRegistryState& item_registry,
		CharacterInventoryState& inventory,
		EquipmentState& equipment)
	{
		ItemCommandResult result{};
		result.request_id = authenticated_command.context.request_id;
		const auto fail = [&result](ItemCommandResultCode code, const char* reason)
		{
			result.code = code;
			result.message_key = reason;
			return result;
		};

		const EquipItemCommand& command = authenticated_command.payload;
		if (!character.identity.character_id.isValid()
			|| character.identity.account_id != item_registry.account_id
			|| authenticated_command.context.character_id != character.identity.character_id
			|| inventory.character_id != character.identity.character_id
			|| equipment.character_id != character.identity.character_id)
		{
			return fail(ItemCommandResultCode::CharacterNotFound, "character_context_mismatch");
		}
		if (!command.item_instance_id.isValid()
			|| command.requested_slot == EquipmentSlot::None)
		{
			return fail(ItemCommandResultCode::InvalidRequest, "invalid_equip_request");
		}
		std::size_t matching_instance_index = item_registry.instances.size();
		for (std::size_t index = 0; index < item_registry.instances.size(); ++index)
		{
			if (item_registry.instances[index].instance_id == command.item_instance_id)
			{
				if (matching_instance_index != item_registry.instances.size())
				{
					return fail(ItemCommandResultCode::Conflict, "duplicate_item_instance_id");
				}
				matching_instance_index = index;
			}
		}
		if (matching_instance_index == item_registry.instances.size())
		{
			return fail(ItemCommandResultCode::ItemNotFound, "item_instance_not_found");
		}

		ItemInstance& item = item_registry.instances[matching_instance_index];
		if (item.owner_account_id != character.identity.account_id
			|| (item.owner_character_id.isValid() && item.owner_character_id != character.identity.character_id)
			|| item.definition_id != definition.id)
		{
			return fail(ItemCommandResultCode::ItemNotFound, "item_owner_or_definition_mismatch");
		}
		if (item.binding_state == ItemBindingState::BoundToCharacter
			&& item.bound_character_id != character.identity.character_id)
		{
			return fail(ItemCommandResultCode::RequirementNotMet, "item_bound_to_other_character");
		}
		if (item.binding_state == ItemBindingState::BoundToAccount
			&& item.bound_account_id != character.identity.account_id)
		{
			return fail(ItemCommandResultCode::RequirementNotMet, "item_bound_to_other_account");
		}
		if (item.quantity == 0)
		{
			return fail(ItemCommandResultCode::InvalidQuantity, "empty_item_stack");
		}
		if (definition.durability.enabled && item.durability.current == 0)
		{
			return fail(ItemCommandResultCode::ItemBroken, "item_broken");
		}

		const auto allowed_slot = std::find(
			definition.allowed_equipment_slots.begin(),
			definition.allowed_equipment_slots.end(),
			command.requested_slot);
		if (allowed_slot == definition.allowed_equipment_slots.end())
		{
			return fail(ItemCommandResultCode::InvalidEquipmentSlot, "equipment_slot_not_allowed");
		}
		const auto& requirements = definition.requirements;
		if (character.growth.level < requirements.minimum_character_level
			|| (requirements.maximum_character_level != 0
				&& character.growth.level > requirements.maximum_character_level))
		{
			return fail(ItemCommandResultCode::RequirementNotMet, "character_level_requirement");
		}
		if (!requirements.allowed_classes.empty()
			&& std::find(requirements.allowed_classes.begin(), requirements.allowed_classes.end(), character.identity.class_id)
				== requirements.allowed_classes.end())
		{
			return fail(ItemCommandResultCode::RequirementNotMet, "character_class_requirement");
		}
		if (!requirements.allowed_races.empty()
			&& std::find(requirements.allowed_races.begin(), requirements.allowed_races.end(), character.identity.race_id)
				== requirements.allowed_races.end())
		{
			return fail(ItemCommandResultCode::RequirementNotMet, "character_race_requirement");
		}

		InventorySlotState* source_slot = nullptr;
		for (CharacterInventoryContainerState& container : inventory.containers)
		{
			for (InventorySlotState& slot : container.slots)
			{
				if (slot.item_instance_id == command.item_instance_id)
				{
					if (source_slot != nullptr)
					{
						return fail(ItemCommandResultCode::Conflict, "item_placed_multiple_times");
					}
					source_slot = &slot;
				}
			}
		}
		if (source_slot == nullptr)
		{
			return fail(ItemCommandResultCode::ItemNotFound, "item_not_in_character_inventory");
		}

		EquippedItemState* equipped_slot = nullptr;
		for (EquippedItemState& equipped : equipment.equipped_items)
		{
			if (equipped.slot == command.requested_slot)
			{
				equipped_slot = &equipped;
				break;
			}
		}

		const ItemInstanceId previous_item = equipped_slot ? equipped_slot->item_instance_id : ItemInstanceId{};
		if (previous_item == command.item_instance_id)
		{
			return fail(ItemCommandResultCode::Conflict, "item_already_equipped");
		}
		if (equipped_slot == nullptr)
		{
			equipment.equipped_items.push_back({command.requested_slot, command.item_instance_id});
		}
		else
		{
			equipped_slot->item_instance_id = command.item_instance_id;
		}
		source_slot->item_instance_id = previous_item;
		++inventory.revision;
		++equipment.revision;
		++character.revision;

		result.code = ItemCommandResultCode::Success;
		result.revisions.character_revision = character.revision;
		result.revisions.item_registry_revision = item_registry.revision;
		result.revisions.character_inventory_revision = inventory.revision;
		result.revisions.equipment_revision = equipment.revision;
		result.affected_item_instance_ids.push_back(command.item_instance_id);
		if (previous_item.isValid()) result.affected_item_instance_ids.push_back(previous_item);
		result.item_registry = item_registry;
		result.character_inventory = inventory;
		result.equipment = equipment;
		return result;
	}
}
