#pragma once

// Versioned persistence boundaries for account-owned and character-owned
// aggregates. Mail/trade/temporary inventories intentionally appear in
// neither snapshot and require their own lifecycle-specific persistence.

#include "CharacterTypes.h"
#include "CombatTypes.h"
#include "ItemTypes.h"
#include "QuestTypes.h"
#include "SkillTypes.h"
#include "WorldTypes.h"

#include <cstdint>
#include <vector>

namespace mmo
{
	inline constexpr std::uint32_t PersistedAccountSnapshotSchemaVersion = 1;
	inline constexpr std::uint32_t PersistedCharacterSnapshotSchemaVersion = 2;

	// Revisions identify the exact static definition sets used when the
	// snapshot was saved. Loading code must migrate or reject incompatible
	// revisions instead of silently reinterpreting persisted instances.
	struct DefinitionSetRevisions
	{
		std::uint64_t character_definitions_revision{};
		std::uint64_t status_effect_definitions_revision{};
		std::uint64_t skill_definitions_revision{};
		std::uint64_t currency_definitions_revision{};
		std::uint64_t item_affix_definitions_revision{};
		std::uint64_t item_definitions_revision{};
		std::uint64_t quest_definitions_revision{};
		std::uint64_t monster_ai_definitions_revision{};
		std::uint64_t monster_definitions_revision{};
		std::uint64_t monster_spawn_definitions_revision{};
		std::uint64_t loot_table_definitions_revision{};
		std::uint64_t npc_definitions_revision{};
		std::uint64_t shop_definitions_revision{};
	};

	struct SkillCooldownCollectionState
	{
		CharacterId character_id{};
		std::uint64_t revision{};
		std::vector<SkillCooldownState> cooldowns{};
		TimestampMs global_ready_at_ms{};
	};

	struct StatusEffectCollectionState
	{
		CharacterId character_id{};
		EntityId entity_id{};
		std::uint64_t revision{};
		std::vector<StatusEffectInstance> status_effects{};
	};

	// The account snapshot owns the one normalized ItemInstance registry. All
	// placements in account/character snapshots reference registry IDs only.
	struct PersistedAccountSnapshot
	{
		std::uint32_t snapshot_schema_version{PersistedAccountSnapshotSchemaVersion};
		std::uint32_t domain_schema_version{DomainSchemaVersion};
		std::uint64_t snapshot_revision{};
		TimestampMs saved_at_ms{};
		DefinitionSetRevisions definition_revisions{};
		AccountId account_id{};
		ItemInstanceRegistryState item_registry{};
		AccountInventoryState inventory{};
		AccountWalletState wallet{};
	};

	struct PersistedCharacterSnapshot
	{
		std::uint32_t snapshot_schema_version{PersistedCharacterSnapshotSchemaVersion};
		std::uint32_t domain_schema_version{DomainSchemaVersion};
		std::uint64_t snapshot_revision{};
		// Revision of the account-owned registry required by inventory,
		// equipment, container, and socket ItemInstanceId references.
		std::uint64_t required_item_registry_revision{};
		TimestampMs saved_at_ms{};
		DefinitionSetRevisions definition_revisions{};
		CharacterState character{};
		CharacterInventoryState inventory{};
		EquipmentState equipment{};
		CharacterWalletState wallet{};
		SkillBookState skills{};
		SkillCooldownCollectionState cooldowns{};
		StatusEffectCollectionState status_effects{};
		QuestJournalState quests{};
		ReputationState reputation{};
		ShopPurchaseLedgerState shop_purchase_ledger{};
	};
}
