#pragma once

// Explicit little-endian codec for the versioned MMO bootstrap/equipment
// payloads. This is intentionally independent from LegacyV1's XOR frame; a
// transport adapter puts these bytes inside a versioned message frame.

#include "CharacterBootstrapTypes.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <unordered_set>
#include <vector>

namespace mmo::wire
{
	inline constexpr std::size_t MaximumBootstrapNameBytes = 4096;
	inline constexpr std::size_t MaximumBootstrapItems = 384;
	inline constexpr std::size_t MaximumBootstrapContainers = 16;
	inline constexpr std::size_t MaximumBootstrapEquippedItems = 32;
	inline constexpr std::size_t MaximumItemModifiers = 16;
	inline constexpr std::size_t MaximumItemAffixes = 8;
	inline constexpr std::size_t MaximumAffixModifiers = 8;
	inline constexpr std::size_t MaximumItemSockets = 16;
	inline constexpr std::size_t MaximumEmbeddedGemStacks = 8;
	inline constexpr std::size_t MaximumCrafterNameBytes = 128;
	inline constexpr std::size_t MaximumReasonKeyBytes = 512;
	// Gate's configured send buffer is 64 KiB. Reserve framing headroom and
	// reject an oversized application payload before it reaches legacy I/O.
	inline constexpr std::size_t MaximumMmoWirePayloadBytes = 60 * 1024;

	inline bool IsValidUtf8(std::string_view value) noexcept
	{
		for (std::size_t index = 0; index < value.size();)
		{
			const std::uint8_t first = static_cast<std::uint8_t>(value[index]);
			std::uint32_t code_point = 0;
			std::size_t sequence_length = 0;
			std::uint32_t minimum_code_point = 0;
			if (first <= 0x7fu)
			{
				++index;
				continue;
			}
			if (first >= 0xc2u && first <= 0xdfu)
			{
				code_point = first & 0x1fu;
				sequence_length = 2;
				minimum_code_point = 0x80u;
			}
			else if (first >= 0xe0u && first <= 0xefu)
			{
				code_point = first & 0x0fu;
				sequence_length = 3;
				minimum_code_point = 0x800u;
			}
			else if (first >= 0xf0u && first <= 0xf4u)
			{
				code_point = first & 0x07u;
				sequence_length = 4;
				minimum_code_point = 0x10000u;
			}
			else
			{
				return false;
			}

			if (index + sequence_length > value.size()) return false;
			for (std::size_t continuation = 1; continuation < sequence_length; ++continuation)
			{
				const std::uint8_t byte = static_cast<std::uint8_t>(value[index + continuation]);
				if ((byte & 0xc0u) != 0x80u) return false;
				code_point = (code_point << 6u) | (byte & 0x3fu);
			}
			if (code_point < minimum_code_point || code_point > 0x10ffffu
				|| (code_point >= 0xd800u && code_point <= 0xdfffu))
			{
				return false;
			}
			index += sequence_length;
		}
		return true;
	}

	enum class DecodeStatus : std::uint8_t
	{
		Success = 0,
		Truncated = 1,
		InvalidValue = 2,
		UnsupportedVersion = 3,
		TrailingBytes = 4,
		LimitExceeded = 5
	};

	class Writer
	{
	public:
		std::vector<std::uint8_t> bytes{};

		void u8(std::uint8_t value) { bytes.push_back(value); }

		void u16(std::uint16_t value)
		{
			bytes.push_back(static_cast<std::uint8_t>(value & 0xffu));
			bytes.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
		}

		void u32(std::uint32_t value)
		{
			for (std::uint32_t shift = 0; shift < 32; shift += 8)
			{
				bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xffu));
			}
		}

		void u64(std::uint64_t value)
		{
			for (std::uint32_t shift = 0; shift < 64; shift += 8)
			{
				bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xffu));
			}
		}

		bool string16(const std::string& value)
		{
			if (value.size() > std::numeric_limits<std::uint16_t>::max() || !IsValidUtf8(value))
			{
				return false;
			}
			u16(static_cast<std::uint16_t>(value.size()));
			bytes.insert(bytes.end(), value.begin(), value.end());
			return true;
		}
	};

	class Reader
	{
	public:
		explicit Reader(std::span<const std::uint8_t> input) : input_(input) {}

		bool u8(std::uint8_t& value)
		{
			if (!require(1)) return false;
			value = input_[offset_++];
			return true;
		}

		bool u16(std::uint16_t& value)
		{
			if (!require(2)) return false;
			value = static_cast<std::uint16_t>(input_[offset_])
				| (static_cast<std::uint16_t>(input_[offset_ + 1]) << 8u);
			offset_ += 2;
			return true;
		}

		bool u32(std::uint32_t& value)
		{
			if (!require(4)) return false;
			value = static_cast<std::uint32_t>(input_[offset_])
				| (static_cast<std::uint32_t>(input_[offset_ + 1]) << 8u)
				| (static_cast<std::uint32_t>(input_[offset_ + 2]) << 16u)
				| (static_cast<std::uint32_t>(input_[offset_ + 3]) << 24u);
			offset_ += 4;
			return true;
		}

		bool u64(std::uint64_t& value)
		{
			if (!require(8)) return false;
			value = 0;
			for (std::uint32_t shift = 0; shift < 64; shift += 8)
			{
				value |= static_cast<std::uint64_t>(input_[offset_++]) << shift;
			}
			return true;
		}

		bool string16(std::string& value, std::size_t maximum_bytes)
		{
			std::uint16_t length = 0;
			if (!u16(length))
			{
				return false;
			}
			if (length > maximum_bytes)
			{
				limit_exceeded_ = true;
				return false;
			}
			if (!require(length)) return false;
			value.assign(reinterpret_cast<const char*>(input_.data() + offset_), length);
			offset_ += length;
			if (!IsValidUtf8(value))
			{
				invalid_value_ = true;
				return false;
			}
			return true;
		}

		[[nodiscard]] bool at_end() const noexcept { return offset_ == input_.size(); }
		[[nodiscard]] bool has_invalid_value() const noexcept { return invalid_value_; }
		[[nodiscard]] bool has_limit_exceeded() const noexcept { return limit_exceeded_; }
		[[nodiscard]] std::span<const std::uint8_t> remaining() const noexcept
		{
			return input_.subspan(offset_);
		}

	private:
		bool require(std::size_t count) const noexcept
		{
			return count <= input_.size() - (offset_ <= input_.size() ? offset_ : input_.size());
		}

		std::span<const std::uint8_t> input_{};
		std::size_t offset_{};
		bool invalid_value_{};
		bool limit_exceeded_{};
	};

	inline bool EncodeRequestEnvelope(
		RequestId request_id,
		std::span<const std::uint8_t> payload,
		std::vector<std::uint8_t>& output)
	{
		if (!request_id.isValid()
			|| payload.size() > MaximumMmoWirePayloadBytes - sizeof(std::uint64_t)) return false;
		Writer writer;
		writer.u64(request_id.value);
		writer.bytes.insert(writer.bytes.end(), payload.begin(), payload.end());
		output = std::move(writer.bytes);
		return true;
	}

	inline DecodeStatus DecodeRequestEnvelope(
		std::span<const std::uint8_t> input,
		RequestId& request_id,
		std::span<const std::uint8_t>& payload)
	{
		if (input.size() > MaximumMmoWirePayloadBytes) return DecodeStatus::LimitExceeded;
		Reader reader(input);
		if (!reader.u64(request_id.value)) return DecodeStatus::Truncated;
		if (!request_id.isValid()) return DecodeStatus::InvalidValue;
		payload = reader.remaining();
		return DecodeStatus::Success;
	}

	inline bool EncodeCharacterBootstrapRequest(
		const CharacterBootstrapRequest& request,
		std::vector<std::uint8_t>& output)
	{
		if (request.requested_schema_version != CharacterBootstrapSchemaVersion
			|| request.known_snapshot_revision != 0)
		{
			return false;
		}
		Writer writer;
		writer.u32(request.requested_schema_version);
		writer.u64(request.known_snapshot_revision);
		output = std::move(writer.bytes);
		return true;
	}

	inline DecodeStatus DecodeCharacterBootstrapRequest(
		std::span<const std::uint8_t> input,
		CharacterBootstrapRequest& request)
	{
		Reader reader(input);
		if (!reader.u32(request.requested_schema_version)
			|| !reader.u64(request.known_snapshot_revision))
		{
			return DecodeStatus::Truncated;
		}
		if (request.requested_schema_version != CharacterBootstrapSchemaVersion)
		{
			return DecodeStatus::UnsupportedVersion;
		}
		if (request.known_snapshot_revision != 0) return DecodeStatus::InvalidValue;
		return reader.at_end() ? DecodeStatus::Success : DecodeStatus::TrailingBytes;
	}

	inline bool EncodeEquipItemRequest(
		const EquipItemCommand& request,
		std::vector<std::uint8_t>& output)
	{
		if (!request.item_instance_id.isValid()
			|| request.requested_slot == EquipmentSlot::None
			|| static_cast<std::uint8_t>(request.requested_slot) > static_cast<std::uint8_t>(EquipmentSlot::Ranged))
		{
			return false;
		}
		Writer writer;
		writer.u64(request.item_instance_id.value);
		writer.u8(static_cast<std::uint8_t>(request.requested_slot));
		output = std::move(writer.bytes);
		return true;
	}

	inline DecodeStatus DecodeEquipItemRequest(
		std::span<const std::uint8_t> input,
		EquipItemCommand& request)
	{
		Reader reader(input);
		std::uint8_t slot = 0;
		if (!reader.u64(request.item_instance_id.value) || !reader.u8(slot))
		{
			return DecodeStatus::Truncated;
		}
		request.requested_slot = static_cast<EquipmentSlot>(slot);
		if (!request.item_instance_id.isValid()
			|| request.requested_slot == EquipmentSlot::None
			|| slot > static_cast<std::uint8_t>(EquipmentSlot::Ranged))
		{
			return DecodeStatus::InvalidValue;
		}
		return reader.at_end() ? DecodeStatus::Success : DecodeStatus::TrailingBytes;
	}

	inline bool IsValidAttributeType(AttributeType attribute) noexcept
	{
		switch (attribute)
		{
		case AttributeType::Strength:
		case AttributeType::Agility:
		case AttributeType::Stamina:
		case AttributeType::Intellect:
		case AttributeType::Spirit:
		case AttributeType::MaxHealth:
		case AttributeType::MaxMana:
		case AttributeType::MaxRage:
		case AttributeType::MaxEnergy:
		case AttributeType::MaxStamina:
		case AttributeType::PhysicalAttack:
		case AttributeType::SpellPower:
		case AttributeType::HealingPower:
		case AttributeType::Armor:
		case AttributeType::MagicResistance:
		case AttributeType::HitRating:
		case AttributeType::CriticalRating:
		case AttributeType::HasteRating:
		case AttributeType::ExpertiseRating:
		case AttributeType::ArmorPenetration:
		case AttributeType::SpellPenetration:
		case AttributeType::DodgeRating:
		case AttributeType::ParryRating:
		case AttributeType::BlockRating:
		case AttributeType::Resilience:
		case AttributeType::Tenacity:
		case AttributeType::MoveSpeed:
		case AttributeType::AttackSpeed:
		case AttributeType::CastSpeed:
		case AttributeType::CooldownReduction:
		case AttributeType::LifeSteal:
		case AttributeType::HealthRegen:
		case AttributeType::ManaRegen:
		case AttributeType::StaminaRegen:
			return true;
		}
		return false;
	}

	inline bool EncodeRolledModifier(
		Writer& writer,
		const RolledItemModifierState& modifier)
	{
		if (!IsValidAttributeType(modifier.attribute)
			|| static_cast<std::uint8_t>(modifier.operation)
				> static_cast<std::uint8_t>(ModifierOperation::ClampMax)
			|| !std::isfinite(modifier.value))
		{
			return false;
		}
		writer.u16(static_cast<std::uint16_t>(modifier.attribute));
		writer.u8(static_cast<std::uint8_t>(modifier.operation));
		writer.u64(std::bit_cast<std::uint64_t>(modifier.value));
		return true;
	}

	inline DecodeStatus DecodeRolledModifier(
		Reader& reader,
		RolledItemModifierState& modifier)
	{
		std::uint16_t attribute = 0;
		std::uint8_t operation = 0;
		std::uint64_t value_bits = 0;
		if (!reader.u16(attribute) || !reader.u8(operation) || !reader.u64(value_bits))
		{
			return DecodeStatus::Truncated;
		}
		modifier.attribute = static_cast<AttributeType>(attribute);
		modifier.operation = static_cast<ModifierOperation>(operation);
		modifier.value = std::bit_cast<double>(value_bits);
		if (!IsValidAttributeType(modifier.attribute)
			|| operation > static_cast<std::uint8_t>(ModifierOperation::ClampMax)
			|| !std::isfinite(modifier.value))
		{
			return DecodeStatus::InvalidValue;
		}
		return DecodeStatus::Success;
	}

	inline bool EncodeItemInstance(Writer& writer, const ItemInstance& instance)
	{
		if (!instance.instance_id.isValid() || !instance.definition_id.isValid()
			|| !instance.owner_account_id.isValid() || !instance.owner_character_id.isValid()
			|| instance.quantity == 0
			|| static_cast<std::uint8_t>(instance.binding_state)
				> static_cast<std::uint8_t>(ItemBindingState::BoundToAccount)
			|| instance.durability.current > instance.durability.maximum
			|| instance.rolled_modifiers.size() > MaximumItemModifiers
			|| instance.affixes.size() > MaximumItemAffixes
			|| instance.sockets.size() > MaximumItemSockets
			|| instance.embedded_gems.size() > MaximumEmbeddedGemStacks
			|| instance.crafted_by_name.size() > MaximumCrafterNameBytes
			|| instance.created_at_ms < 0 || instance.expires_at_ms < 0)
		{
			return false;
		}
		writer.u64(instance.instance_id.value);
		writer.u32(instance.definition_id.value);
		writer.u64(instance.owner_account_id.value);
		writer.u64(instance.owner_character_id.value);
		writer.u8(static_cast<std::uint8_t>(instance.binding_state));
		writer.u64(instance.bound_account_id.value);
		writer.u64(instance.bound_character_id.value);
		writer.u32(instance.quantity);
		writer.u32(instance.durability.current);
		writer.u32(instance.durability.maximum);
		writer.u8(static_cast<std::uint8_t>(instance.rolled_modifiers.size()));
		for (const RolledItemModifierState& modifier : instance.rolled_modifiers)
		{
			if (!EncodeRolledModifier(writer, modifier)) return false;
		}
		writer.u8(static_cast<std::uint8_t>(instance.affixes.size()));
		for (const ItemAffixState& affix : instance.affixes)
		{
			if (!affix.affix_id.isValid()
				|| affix.rolled_modifiers.size() > MaximumAffixModifiers) return false;
			writer.u32(affix.affix_id.value);
			writer.u16(affix.tier);
			writer.u8(static_cast<std::uint8_t>(affix.rolled_modifiers.size()));
			for (const RolledItemModifierState& modifier : affix.rolled_modifiers)
			{
				if (!EncodeRolledModifier(writer, modifier)) return false;
			}
		}
		writer.u8(static_cast<std::uint8_t>(instance.sockets.size()));
		for (const SocketState& socket : instance.sockets)
		{
			if (static_cast<std::uint8_t>(socket.color)
				> static_cast<std::uint8_t>(SocketColor::Purple)) return false;
			writer.u8(socket.index);
			writer.u8(static_cast<std::uint8_t>(socket.color));
			writer.u8(socket.unlocked ? 1 : 0);
			writer.u64(socket.inserted_gem_instance_id.value);
		}
		writer.u8(static_cast<std::uint8_t>(instance.embedded_gems.size()));
		for (const EmbeddedGemStackState& gem : instance.embedded_gems)
		{
			if (gem.color == SocketColor::None || gem.count == 0
				|| static_cast<std::uint8_t>(gem.color)
					> static_cast<std::uint8_t>(SocketColor::Purple)) return false;
			writer.u8(static_cast<std::uint8_t>(gem.color));
			writer.u16(gem.count);
		}
		if (!writer.string16(instance.crafted_by_name)) return false;
		writer.u64(instance.created_at_ms);
		writer.u64(instance.expires_at_ms);
		writer.u64(instance.revision);
		return true;
	}

	inline DecodeStatus DecodeItemInstance(Reader& reader, ItemInstance& instance)
	{
		std::uint8_t binding = 0;
		std::uint8_t modifier_count = 0;
		std::uint8_t affix_count = 0;
		std::uint8_t socket_count = 0;
		std::uint8_t embedded_gem_count = 0;
		if (!reader.u64(instance.instance_id.value)
			|| !reader.u32(instance.definition_id.value)
			|| !reader.u64(instance.owner_account_id.value)
			|| !reader.u64(instance.owner_character_id.value)
			|| !reader.u8(binding)
			|| !reader.u64(instance.bound_account_id.value)
			|| !reader.u64(instance.bound_character_id.value)
			|| !reader.u32(instance.quantity)
			|| !reader.u32(instance.durability.current)
			|| !reader.u32(instance.durability.maximum)
			|| !reader.u8(modifier_count))
		{
			return DecodeStatus::Truncated;
		}
		instance.binding_state = static_cast<ItemBindingState>(binding);
		if (!instance.instance_id.isValid() || !instance.definition_id.isValid()
			|| !instance.owner_account_id.isValid() || !instance.owner_character_id.isValid()
			|| instance.quantity == 0
			|| binding > static_cast<std::uint8_t>(ItemBindingState::BoundToAccount)
			|| instance.durability.current > instance.durability.maximum)
		{
			return DecodeStatus::InvalidValue;
		}
		if (modifier_count > MaximumItemModifiers) return DecodeStatus::LimitExceeded;
		instance.rolled_modifiers.clear();
		instance.rolled_modifiers.reserve(modifier_count);
		for (std::uint8_t index = 0; index < modifier_count; ++index)
		{
			RolledItemModifierState modifier{};
			const DecodeStatus status = DecodeRolledModifier(reader, modifier);
			if (status != DecodeStatus::Success) return status;
			instance.rolled_modifiers.push_back(modifier);
		}
		if (!reader.u8(affix_count)) return DecodeStatus::Truncated;
		if (affix_count > MaximumItemAffixes) return DecodeStatus::LimitExceeded;
		instance.affixes.clear();
		instance.affixes.reserve(affix_count);
		for (std::uint8_t index = 0; index < affix_count; ++index)
		{
			ItemAffixState affix{};
			std::uint8_t affix_modifier_count = 0;
			if (!reader.u32(affix.affix_id.value) || !reader.u16(affix.tier)
				|| !reader.u8(affix_modifier_count)) return DecodeStatus::Truncated;
			if (!affix.affix_id.isValid()) return DecodeStatus::InvalidValue;
			if (affix_modifier_count > MaximumAffixModifiers) return DecodeStatus::LimitExceeded;
			affix.rolled_modifiers.reserve(affix_modifier_count);
			for (std::uint8_t modifier_index = 0;
				modifier_index < affix_modifier_count; ++modifier_index)
			{
				RolledItemModifierState modifier{};
				const DecodeStatus status = DecodeRolledModifier(reader, modifier);
				if (status != DecodeStatus::Success) return status;
				affix.rolled_modifiers.push_back(modifier);
			}
			instance.affixes.push_back(std::move(affix));
		}
		if (!reader.u8(socket_count)) return DecodeStatus::Truncated;
		if (socket_count > MaximumItemSockets) return DecodeStatus::LimitExceeded;
		instance.sockets.clear();
		instance.sockets.reserve(socket_count);
		for (std::uint8_t index = 0; index < socket_count; ++index)
		{
			SocketState socket{};
			std::uint8_t color = 0;
			std::uint8_t unlocked = 0;
			if (!reader.u8(socket.index) || !reader.u8(color) || !reader.u8(unlocked)
				|| !reader.u64(socket.inserted_gem_instance_id.value)) return DecodeStatus::Truncated;
			if (color > static_cast<std::uint8_t>(SocketColor::Purple) || unlocked > 1)
				return DecodeStatus::InvalidValue;
			socket.color = static_cast<SocketColor>(color);
			socket.unlocked = unlocked != 0;
			instance.sockets.push_back(socket);
		}
		if (!reader.u8(embedded_gem_count)) return DecodeStatus::Truncated;
		if (embedded_gem_count > MaximumEmbeddedGemStacks) return DecodeStatus::LimitExceeded;
		instance.embedded_gems.clear();
		instance.embedded_gems.reserve(embedded_gem_count);
		for (std::uint8_t index = 0; index < embedded_gem_count; ++index)
		{
			EmbeddedGemStackState gem{};
			std::uint8_t color = 0;
			if (!reader.u8(color) || !reader.u16(gem.count)) return DecodeStatus::Truncated;
			if (color == 0 || color > static_cast<std::uint8_t>(SocketColor::Purple)
				|| gem.count == 0) return DecodeStatus::InvalidValue;
			gem.color = static_cast<SocketColor>(color);
			instance.embedded_gems.push_back(gem);
		}
		std::uint64_t created_at_ms = 0;
		std::uint64_t expires_at_ms = 0;
		if (!reader.string16(instance.crafted_by_name, MaximumCrafterNameBytes)
			|| !reader.u64(created_at_ms)
			|| !reader.u64(expires_at_ms)
			|| !reader.u64(instance.revision))
		{
			if (reader.has_limit_exceeded()) return DecodeStatus::LimitExceeded;
			return reader.has_invalid_value() ? DecodeStatus::InvalidValue : DecodeStatus::Truncated;
		}
		if (created_at_ms > static_cast<std::uint64_t>(std::numeric_limits<TimestampMs>::max())
			|| expires_at_ms > static_cast<std::uint64_t>(std::numeric_limits<TimestampMs>::max()))
		{
			return DecodeStatus::InvalidValue;
		}
		instance.created_at_ms = static_cast<TimestampMs>(created_at_ms);
		instance.expires_at_ms = static_cast<TimestampMs>(expires_at_ms);
		return DecodeStatus::Success;
	}

	inline bool ValidateBootstrapItemTopology(
		const CharacterBootstrapSnapshot& snapshot)
	{
		std::unordered_set<std::uint64_t> registry_ids;
		registry_ids.reserve(snapshot.item_registry.instances.size());
		for (const ItemInstance& instance : snapshot.item_registry.instances)
		{
			if (!instance.instance_id.isValid()
				|| !registry_ids.insert(instance.instance_id.value).second) return false;
		}

		std::unordered_set<std::uint64_t> placed_ids;
		std::unordered_set<std::uint64_t> container_ids;
		for (const CharacterInventoryContainerState& container : snapshot.inventory.containers)
		{
			if (!container.container_id.isValid()
				|| !container_ids.insert(container.container_id.value).second) return false;
			if (container.backing_item_instance_id.isValid()
				&& registry_ids.find(container.backing_item_instance_id.value) == registry_ids.end())
				return false;
			std::unordered_set<std::uint16_t> slot_indexes;
			for (const InventorySlotState& slot : container.slots)
			{
				if (slot.slot_index >= container.capacity || !slot.item_instance_id.isValid()
					|| registry_ids.find(slot.item_instance_id.value) == registry_ids.end()
					|| !slot_indexes.insert(slot.slot_index).second
					|| !placed_ids.insert(slot.item_instance_id.value).second) return false;
			}
		}

		std::unordered_set<std::uint8_t> equipment_slots;
		for (const EquippedItemState& equipped : snapshot.equipment.equipped_items)
		{
			const std::uint8_t slot = static_cast<std::uint8_t>(equipped.slot);
			if (equipped.slot == EquipmentSlot::None
				|| slot > static_cast<std::uint8_t>(EquipmentSlot::Ranged)
				|| registry_ids.find(equipped.item_instance_id.value) == registry_ids.end()
				|| !equipment_slots.insert(slot).second
				|| !placed_ids.insert(equipped.item_instance_id.value).second) return false;
		}

		for (const ItemInstance& instance : snapshot.item_registry.instances)
		{
			for (const SocketState& socket : instance.sockets)
			{
				if (!socket.inserted_gem_instance_id.isValid()) continue;
				if (registry_ids.find(socket.inserted_gem_instance_id.value) == registry_ids.end()
					|| !placed_ids.insert(socket.inserted_gem_instance_id.value).second) return false;
			}
		}
		return placed_ids.size() == registry_ids.size();
	}

	inline bool EncodeCharacterBootstrapSnapshot(
		const CharacterBootstrapSnapshot& snapshot,
		std::vector<std::uint8_t>& output)
	{
		if (snapshot.schema_version != CharacterBootstrapSchemaVersion
			|| !snapshot.account_id.isValid()
			|| !snapshot.character_id.isValid()
			|| !snapshot.entity_id.isValid()
			|| snapshot.character_name.size() > MaximumBootstrapNameBytes
			|| snapshot.item_registry.account_id != snapshot.account_id
			|| snapshot.inventory.character_id != snapshot.character_id
			|| snapshot.equipment.character_id != snapshot.character_id
			|| snapshot.item_registry.instances.size() > MaximumBootstrapItems
			|| snapshot.inventory.containers.size() > MaximumBootstrapContainers
			|| snapshot.equipment.equipped_items.size() > MaximumBootstrapEquippedItems
			|| !ValidateBootstrapItemTopology(snapshot))
		{
			return false;
		}
		Writer writer;
		writer.u32(snapshot.schema_version);
		writer.u64(snapshot.account_id.value);
		writer.u64(snapshot.character_id.value);
		writer.u64(snapshot.entity_id.value);
		if (!writer.string16(snapshot.character_name)) return false;
		writer.u32(snapshot.level);
		writer.u64(snapshot.experience);
		writer.u64(static_cast<std::uint64_t>(snapshot.gold));
		writer.u64(static_cast<std::uint64_t>(snapshot.diamonds));
		writer.u64(snapshot.character_revision);

		writer.u64(snapshot.item_registry.account_id.value);
		writer.u64(snapshot.item_registry.revision);
		writer.u16(static_cast<std::uint16_t>(snapshot.item_registry.instances.size()));
		for (const ItemInstance& instance : snapshot.item_registry.instances)
		{
			if (instance.owner_account_id != snapshot.account_id
				|| instance.owner_character_id != snapshot.character_id
				|| !EncodeItemInstance(writer, instance)) return false;
		}

		writer.u64(snapshot.inventory.character_id.value);
		writer.u64(snapshot.inventory.revision);
		writer.u8(static_cast<std::uint8_t>(snapshot.inventory.containers.size()));
		for (const CharacterInventoryContainerState& container : snapshot.inventory.containers)
		{
			if (!container.container_id.isValid()
				|| static_cast<std::uint8_t>(container.kind)
					> static_cast<std::uint8_t>(CharacterInventoryContainerKind::CharacterBank)
				|| container.slots.size() > container.capacity
				|| container.slots.size() > MaximumBootstrapItems)
			{
				return false;
			}
			writer.u64(container.container_id.value);
			writer.u8(static_cast<std::uint8_t>(container.kind));
			writer.u64(container.backing_item_instance_id.value);
			writer.u16(container.capacity);
			writer.u64(container.revision);
			writer.u16(static_cast<std::uint16_t>(container.slots.size()));
			for (const InventorySlotState& slot : container.slots)
			{
				if (slot.slot_index >= container.capacity || !slot.item_instance_id.isValid())
					return false;
				writer.u16(slot.slot_index);
				writer.u64(slot.item_instance_id.value);
			}
		}

		writer.u64(snapshot.equipment.character_id.value);
		writer.u64(snapshot.equipment.revision);
		writer.u8(static_cast<std::uint8_t>(snapshot.equipment.equipped_items.size()));
		for (const EquippedItemState& equipped : snapshot.equipment.equipped_items)
		{
			if (equipped.slot == EquipmentSlot::None
				|| static_cast<std::uint8_t>(equipped.slot)
					> static_cast<std::uint8_t>(EquipmentSlot::Ranged)
				|| !equipped.item_instance_id.isValid()) return false;
			writer.u8(static_cast<std::uint8_t>(equipped.slot));
			writer.u64(equipped.item_instance_id.value);
		}
		if (writer.bytes.size() > MaximumMmoWirePayloadBytes) return false;
		output = std::move(writer.bytes);
		return true;
	}

	inline DecodeStatus DecodeCharacterBootstrapSnapshot(
		std::span<const std::uint8_t> input,
		CharacterBootstrapSnapshot& snapshot)
	{
		if (input.size() > MaximumMmoWirePayloadBytes) return DecodeStatus::LimitExceeded;
		Reader reader(input);
		std::uint16_t item_count = 0;
		std::uint8_t container_count = 0;
		std::uint8_t equipped_count = 0;
		if (!reader.u32(snapshot.schema_version)
			|| !reader.u64(snapshot.account_id.value)
			|| !reader.u64(snapshot.character_id.value)
			|| !reader.u64(snapshot.entity_id.value)
			|| !reader.string16(snapshot.character_name, MaximumBootstrapNameBytes)
			|| !reader.u32(snapshot.level)
			|| !reader.u64(snapshot.experience))
		{
			if (reader.has_limit_exceeded()) return DecodeStatus::LimitExceeded;
			return reader.has_invalid_value() ? DecodeStatus::InvalidValue : DecodeStatus::Truncated;
		}
		std::uint64_t signed_value = 0;
		if (!reader.u64(signed_value)) return DecodeStatus::Truncated;
		snapshot.gold = static_cast<std::int64_t>(signed_value);
		if (!reader.u64(signed_value)) return DecodeStatus::Truncated;
		snapshot.diamonds = static_cast<std::int64_t>(signed_value);
		if (!reader.u64(snapshot.character_revision)) return DecodeStatus::Truncated;
		if (snapshot.schema_version != CharacterBootstrapSchemaVersion)
		{
			return DecodeStatus::UnsupportedVersion;
		}
		if (!snapshot.account_id.isValid() || !snapshot.character_id.isValid()
			|| !snapshot.entity_id.isValid())
		{
			return DecodeStatus::InvalidValue;
		}
		if (!reader.u64(snapshot.item_registry.account_id.value)
			|| !reader.u64(snapshot.item_registry.revision)
			|| !reader.u16(item_count)) return DecodeStatus::Truncated;
		if (snapshot.item_registry.account_id != snapshot.account_id)
			return DecodeStatus::InvalidValue;
		if (item_count > MaximumBootstrapItems) return DecodeStatus::LimitExceeded;
		snapshot.item_registry.instances.clear();
		snapshot.item_registry.instances.reserve(item_count);
		for (std::uint16_t index = 0; index < item_count; ++index)
		{
			ItemInstance instance{};
			const DecodeStatus status = DecodeItemInstance(reader, instance);
			if (status != DecodeStatus::Success) return status;
			if (instance.owner_account_id != snapshot.account_id
				|| instance.owner_character_id != snapshot.character_id)
				return DecodeStatus::InvalidValue;
			snapshot.item_registry.instances.push_back(std::move(instance));
		}

		if (!reader.u64(snapshot.inventory.character_id.value)
			|| !reader.u64(snapshot.inventory.revision)
			|| !reader.u8(container_count)) return DecodeStatus::Truncated;
		if (snapshot.inventory.character_id != snapshot.character_id)
			return DecodeStatus::InvalidValue;
		if (container_count > MaximumBootstrapContainers) return DecodeStatus::LimitExceeded;
		snapshot.inventory.containers.clear();
		snapshot.inventory.containers.reserve(container_count);
		for (std::uint8_t index = 0; index < container_count; ++index)
		{
			CharacterInventoryContainerState container{};
			std::uint8_t kind = 0;
			std::uint16_t slot_count = 0;
			if (!reader.u64(container.container_id.value)
				|| !reader.u8(kind)
				|| !reader.u64(container.backing_item_instance_id.value)
				|| !reader.u16(container.capacity)
				|| !reader.u64(container.revision)
				|| !reader.u16(slot_count))
			{
				return DecodeStatus::Truncated;
			}
			container.kind = static_cast<CharacterInventoryContainerKind>(kind);
			if (!container.container_id.isValid()
				|| kind > static_cast<std::uint8_t>(CharacterInventoryContainerKind::CharacterBank))
			{
				return DecodeStatus::InvalidValue;
			}
			if (slot_count > container.capacity || slot_count > MaximumBootstrapItems)
				return DecodeStatus::LimitExceeded;
			container.slots.reserve(slot_count);
			for (std::uint16_t slot_index = 0; slot_index < slot_count; ++slot_index)
			{
				InventorySlotState slot{};
				if (!reader.u16(slot.slot_index) || !reader.u64(slot.item_instance_id.value))
					return DecodeStatus::Truncated;
				if (slot.slot_index >= container.capacity || !slot.item_instance_id.isValid())
					return DecodeStatus::InvalidValue;
				container.slots.push_back(slot);
			}
			snapshot.inventory.containers.push_back(std::move(container));
		}

		if (!reader.u64(snapshot.equipment.character_id.value)
			|| !reader.u64(snapshot.equipment.revision)
			|| !reader.u8(equipped_count)) return DecodeStatus::Truncated;
		if (snapshot.equipment.character_id != snapshot.character_id)
			return DecodeStatus::InvalidValue;
		if (equipped_count > MaximumBootstrapEquippedItems) return DecodeStatus::LimitExceeded;
		snapshot.equipment.equipped_items.clear();
		snapshot.equipment.equipped_items.reserve(equipped_count);
		for (std::uint8_t index = 0; index < equipped_count; ++index)
		{
			EquippedItemState equipped{};
			std::uint8_t slot = 0;
			if (!reader.u8(slot) || !reader.u64(equipped.item_instance_id.value))
				return DecodeStatus::Truncated;
			equipped.slot = static_cast<EquipmentSlot>(slot);
			if (equipped.slot == EquipmentSlot::None
				|| slot > static_cast<std::uint8_t>(EquipmentSlot::Ranged)
				|| !equipped.item_instance_id.isValid())
			{
				return DecodeStatus::InvalidValue;
			}
			snapshot.equipment.equipped_items.push_back(equipped);
		}
		if (!reader.at_end()) return DecodeStatus::TrailingBytes;
		return ValidateBootstrapItemTopology(snapshot)
			? DecodeStatus::Success
			: DecodeStatus::InvalidValue;
	}

	inline bool EncodeCharacterBootstrapResult(
		const CharacterBootstrapResult& result,
		std::vector<std::uint8_t>& output)
	{
		Writer writer;
		writer.u64(result.request_id.value);
		writer.u16(static_cast<std::uint16_t>(result.code));
		if (!writer.string16(result.reason_key)) return false;
		writer.u8(result.snapshot.has_value() ? 1 : 0);
		if (result.snapshot.has_value())
		{
			std::vector<std::uint8_t> snapshot_bytes;
			if (!EncodeCharacterBootstrapSnapshot(*result.snapshot, snapshot_bytes)) return false;
			writer.bytes.insert(writer.bytes.end(), snapshot_bytes.begin(), snapshot_bytes.end());
		}
		if (writer.bytes.size() > MaximumMmoWirePayloadBytes) return false;
		output = std::move(writer.bytes);
		return true;
	}

	inline DecodeStatus DecodeCharacterBootstrapResult(
		std::span<const std::uint8_t> input,
		CharacterBootstrapResult& result)
	{
		if (input.size() > MaximumMmoWirePayloadBytes) return DecodeStatus::LimitExceeded;
		Reader reader(input);
		std::uint16_t result_code = 0;
		std::uint8_t has_snapshot = 0;
		if (!reader.u64(result.request_id.value) || !reader.u16(result_code)
			|| !reader.string16(result.reason_key, MaximumBootstrapNameBytes)
			|| !reader.u8(has_snapshot))
		{
			if (reader.has_limit_exceeded()) return DecodeStatus::LimitExceeded;
			return reader.has_invalid_value() ? DecodeStatus::InvalidValue : DecodeStatus::Truncated;
		}
		if (has_snapshot > 1) return DecodeStatus::InvalidValue;
		result.code = static_cast<ResultCode>(result_code);
		result.snapshot.reset();
		if (has_snapshot == 0)
		{
			return reader.at_end() ? DecodeStatus::Success : DecodeStatus::TrailingBytes;
		}

		CharacterBootstrapSnapshot snapshot{};
		const DecodeStatus snapshot_status = DecodeCharacterBootstrapSnapshot(reader.remaining(), snapshot);
		if (snapshot_status != DecodeStatus::Success) return snapshot_status;
		result.snapshot = std::move(snapshot);
		return DecodeStatus::Success;
	}

	inline bool EncodeEquipItemResult(
		const EquipItemResult& result,
		std::vector<std::uint8_t>& output)
	{
		if (!result.request_id.isValid()) return false;
		if (result.succeeded()
			&& (!result.equipped_item_instance_id.isValid()
				|| !result.source_container_id.isValid()
				|| result.equipped_slot == EquipmentSlot::None
				|| static_cast<std::uint8_t>(result.equipped_slot)
					> static_cast<std::uint8_t>(EquipmentSlot::Ranged)))
		{
			return false;
		}

		Writer writer;
		writer.u64(result.request_id.value);
		writer.u16(static_cast<std::uint16_t>(result.code));
		if (result.reason_key.size() > MaximumReasonKeyBytes
			|| !writer.string16(result.reason_key))
		{
			return false;
		}
		writer.u64(result.character_revision);
		writer.u64(result.item_registry_revision);
		writer.u64(result.inventory_revision);
		writer.u64(result.equipment_revision);
		writer.u64(result.equipped_item_instance_id.value);
		writer.u64(result.displaced_item_instance_id.value);
		writer.u64(result.source_container_id.value);
		writer.u16(result.source_slot_index);
		writer.u8(static_cast<std::uint8_t>(result.equipped_slot));
		if (writer.bytes.size() > MaximumMmoWirePayloadBytes) return false;
		output = std::move(writer.bytes);
		return true;
	}

	inline DecodeStatus DecodeEquipItemResult(
		std::span<const std::uint8_t> input,
		EquipItemResult& result)
	{
		if (input.size() > MaximumMmoWirePayloadBytes) return DecodeStatus::LimitExceeded;
		Reader reader(input);
		std::uint16_t result_code = 0;
		std::uint8_t equipped_slot = 0;
		if (!reader.u64(result.request_id.value)
			|| !reader.u16(result_code)
			|| !reader.string16(result.reason_key, MaximumReasonKeyBytes)
			|| !reader.u64(result.character_revision)
			|| !reader.u64(result.item_registry_revision)
			|| !reader.u64(result.inventory_revision)
			|| !reader.u64(result.equipment_revision)
			|| !reader.u64(result.equipped_item_instance_id.value)
			|| !reader.u64(result.displaced_item_instance_id.value)
			|| !reader.u64(result.source_container_id.value)
			|| !reader.u16(result.source_slot_index)
			|| !reader.u8(equipped_slot))
		{
			if (reader.has_limit_exceeded()) return DecodeStatus::LimitExceeded;
			return reader.has_invalid_value() ? DecodeStatus::InvalidValue : DecodeStatus::Truncated;
		}
		result.code = static_cast<ItemCommandResultCode>(result_code);
		result.equipped_slot = static_cast<EquipmentSlot>(equipped_slot);
		if (!result.request_id.isValid()
			|| (result_code > static_cast<std::uint16_t>(ItemCommandResultCode::RateLimited)
				&& result.code != ItemCommandResultCode::InternalError)
			|| equipped_slot > static_cast<std::uint8_t>(EquipmentSlot::Ranged))
		{
			return DecodeStatus::InvalidValue;
		}
		if (result.succeeded()
			&& (!result.equipped_item_instance_id.isValid()
				|| !result.source_container_id.isValid()
				|| result.equipped_slot == EquipmentSlot::None))
		{
			return DecodeStatus::InvalidValue;
		}
		return reader.at_end() ? DecodeStatus::Success : DecodeStatus::TrailingBytes;
	}
}
