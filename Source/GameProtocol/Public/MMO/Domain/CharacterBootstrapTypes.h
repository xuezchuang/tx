#pragma once

// Versioned, transport-independent DTOs for the first authenticated world
// snapshot. The payload deliberately contains intent/state fields only; the
// Gate derives account, character, and session identity from its connection.

#include "ItemTypes.h"
#include "ProtocolTypes.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mmo
{
	inline constexpr std::uint32_t CharacterBootstrapSchemaVersion = 3;

	struct CharacterBootstrapRequest
	{
		std::uint32_t requested_schema_version{CharacterBootstrapSchemaVersion};
		// Reserved for a future persisted aggregate revision. Must be zero while
		// the legacy runtime cannot provide authoritative revision semantics.
		std::uint64_t known_snapshot_revision{};
	};

	struct CharacterBootstrapSnapshot
	{
		std::uint32_t schema_version{CharacterBootstrapSchemaVersion};
		AccountId account_id{};
		CharacterId character_id{};
		EntityId entity_id{};
		std::string character_name{};
		std::uint32_t level{};
		std::uint64_t experience{};
		std::int64_t gold{};
		std::int64_t diamonds{};
		// Zero means unavailable: clients must treat this as a full snapshot and
		// must not use these fields for cache validation or optimistic writes.
		std::uint64_t character_revision{};
		ItemInstanceRegistryState item_registry{};
		CharacterInventoryState inventory{};
		EquipmentState equipment{};
	};

	struct CharacterBootstrapResult
	{
		RequestId request_id{};
		ResultCode code{ResultCode::Uninitialized};
		std::string reason_key{};
		std::optional<CharacterBootstrapSnapshot> snapshot{};

		[[nodiscard]] constexpr bool succeeded() const noexcept
		{
			return code == ResultCode::Success && snapshot.has_value();
		}
	};

	struct EquipItemResult
	{
		RequestId request_id{};
		ItemCommandResultCode code{ItemCommandResultCode::Uninitialized};
		std::string reason_key{};
		std::uint64_t character_revision{};
		std::uint64_t item_registry_revision{};
		std::uint64_t inventory_revision{};
		std::uint64_t equipment_revision{};
		ItemInstanceId equipped_item_instance_id{};
		ItemInstanceId displaced_item_instance_id{};
		InventoryContainerId source_container_id{};
		std::uint16_t source_slot_index{};
		EquipmentSlot equipped_slot{EquipmentSlot::None};

		[[nodiscard]] constexpr bool succeeded() const noexcept
		{
			return code == ItemCommandResultCode::Success;
		}
	};
}
