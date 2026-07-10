#pragma once

// Canonical monster, spawn, loot, NPC, and shop domain records.
// These records are transport-independent; the server owns simulation,
// eligibility, loot rolls, stock, and transaction outcomes.

#include "ItemTypes.h"
#include "ProtocolTypes.h"
#include "QuestTypes.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mmo
{
	struct AiProfileIdTag;
	struct LootInstanceIdTag;
	struct ShopIdTag;
	struct ShopOfferIdTag;
	struct DialogueIdTag;

	using AiProfileId = StrongId<AiProfileIdTag, std::uint32_t>;
	using LootInstanceId = StrongId<LootInstanceIdTag, std::uint64_t>;
	using ShopId = StrongId<ShopIdTag, std::uint32_t>;
	using ShopOfferId = StrongId<ShopOfferIdTag, std::uint32_t>;
	using DialogueId = StrongId<DialogueIdTag, std::uint32_t>;

	enum class MonsterRank : std::uint8_t
	{
		Normal = 0,
		Elite = 1,
		Rare = 2,
		RareElite = 3,
		Boss = 4,
		WorldBoss = 5
	};

	enum class MonsterLifeState : std::uint8_t
	{
		Inactive = 0,
		Spawning = 1,
		Alive = 2,
		Dead = 3,
		Despawning = 4
	};

	enum class AiMovementMode : std::uint8_t
	{
		Stationary = 0,
		Wander = 1,
		Patrol = 2,
		Follow = 3,
		Flee = 4
	};

	enum class AiTargetStrategy : std::uint8_t
	{
		NearestHostile = 0,
		HighestThreat = 1,
		LowestHealth = 2,
		RandomHostile = 3,
		CurrentTarget = 4
	};

	enum class SpawnShape : std::uint8_t
	{
		Point = 0,
		Circle = 1,
		Box = 2,
		Path = 3
	};

	enum class LootEntryType : std::uint8_t
	{
		Item = 0,
		Currency = 1,
		NestedTable = 2,
		Nothing = 3
	};

	enum class LootOwnership : std::uint8_t
	{
		Public = 0,
		Personal = 1,
		Party = 2,
		RoundRobin = 3,
		MasterLoot = 4
	};

	enum class LootEntryState : std::uint8_t
	{
		Available = 0,
		Claimed = 1,
		Reserved = 2,
		Expired = 3
	};

	enum class NpcRole : std::uint8_t
	{
		Dialogue = 0,
		QuestGiver = 1,
		QuestTurnIn = 2,
		Vendor = 3,
		Trainer = 4,
		Banker = 5,
		Auctioneer = 6,
		Repairer = 7,
		FlightMaster = 8,
		Innkeeper = 9
	};

	enum class ShopRestockPolicy : std::uint8_t
	{
		Unlimited = 0,
		OnInterval = 1,
		OnServerReset = 2,
		Never = 3
	};

	enum class WorldCommandResultCode : std::uint16_t
	{
		Uninitialized = 0,
		Success = 1,
		InvalidRequest = 2,
		CharacterNotFound = 3,
		EntityNotFound = 4,
		OutOfRange = 5,
		InteractionUnavailable = 6,
		LootNotFound = 7,
		LootExpired = 8,
		NotEligibleForLoot = 9,
		LootEntryUnavailable = 10,
		InventoryFull = 11,
		ShopNotFound = 12,
		OfferNotFound = 13,
		OfferOutOfStock = 14,
		InvalidQuantity = 15,
		RequirementNotMet = 16,
		InsufficientCurrency = 17,
		ItemNotFound = 18,
		ItemCannotBeSold = 19,
		Conflict = 20,
		RateLimited = 21,
		InternalError = 255
	};

	// Static monster and AI definitions.

	struct WorldAttributeDefinition
	{
		AttributeType attribute{AttributeType::Strength};
		double value{};
	};

	struct MonsterResourceDefinition
	{
		ResourceType type{ResourceType::Health};
		double maximum{};
		double regeneration_per_second{};
	};

	struct MonsterAbilityDefinition
	{
		SkillId skill_id{};
		std::uint16_t priority{};
		AiTargetStrategy target_strategy{AiTargetStrategy::CurrentTarget};
		double minimum_range_centimeters{};
		double maximum_range_centimeters{};
		// Health fractions are normalized to [0, 1].
		double minimum_self_health_fraction{};
		double maximum_self_health_fraction{1.0};
		std::uint32_t initial_delay_ms{};
	};

	struct MonsterAiDefinition
	{
		SchemaMetadata metadata{};
		AiProfileId id{};
		AiMovementMode movement_mode{AiMovementMode::Stationary};
		AiTargetStrategy default_target_strategy{AiTargetStrategy::HighestThreat};
		double aggression_radius_centimeters{};
		double assistance_radius_centimeters{};
		double leash_distance_centimeters{};
		double wander_radius_centimeters{};
		std::uint32_t think_interval_ms{};
		std::uint32_t return_home_delay_ms{};
		bool can_call_for_help{};
		bool can_flee{};
		// Health fraction in [0, 1].
		double flee_health_fraction{};
		std::vector<Vector3> patrol_points_centimeters{};
		std::vector<MonsterAbilityDefinition> abilities{};
	};

	struct MonsterDefinition
	{
		SchemaMetadata metadata{};
		MonsterId id{};
		std::string name{};
		std::string description{};
		std::string appearance_asset_key{};
		MonsterRank rank{MonsterRank::Normal};
		FactionId faction_id{};
		std::uint32_t minimum_level{1};
		std::uint32_t maximum_level{1};
		std::vector<WorldAttributeDefinition> base_attributes{};
		std::vector<MonsterResourceDefinition> base_resources{};
		AiProfileId ai_profile_id{};
		LootTableId loot_table_id{};
		std::uint64_t base_experience_reward{};
		bool skinnable{};
	};

	// Runtime monster and spawn state.

	struct MonsterInstanceState
	{
		EntityId entity_id{};
		MonsterId definition_id{};
		SpawnId spawn_id{};
		WorldPosition world_position{};
		std::uint32_t level{};
		MonsterLifeState life_state{MonsterLifeState::Inactive};
		AttributeSet attributes{};
		std::vector<ResourcePool> resources{};
		EntityRef current_target{};
		TimestampMs spawned_at_ms{};
		TimestampMs died_at_ms{};
		std::uint64_t revision{};
	};

	struct MonsterSpawnDefinition
	{
		SchemaMetadata metadata{};
		SpawnId id{};
		MonsterId monster_id{};
		MapId map_id{};
		ZoneId zone_id{};
		SpawnShape shape{SpawnShape::Point};
		Transform origin{};
		Vector3 area_extents_centimeters{};
		double radius_centimeters{};
		std::vector<Vector3> path_points_centimeters{};
		std::uint16_t population_limit{1};
		std::uint32_t respawn_delay_min_ms{};
		std::uint32_t respawn_delay_max_ms{};
		bool enabled{};
	};

	struct MonsterSpawnState
	{
		SpawnId spawn_id{};
		WorldPosition world_position{};
		std::vector<EntityId> active_entity_ids{};
		TimestampMs next_respawn_at_ms{};
		std::uint64_t total_spawn_count{};
		std::uint64_t revision{};
	};

	// Static loot tables and runtime rolled loot.

	struct LootConditionDefinition
	{
		std::uint32_t minimum_character_level{};
		std::uint32_t maximum_character_level{};
		std::vector<ClassId> allowed_classes{};
		std::vector<QuestId> required_active_quests{};
		std::vector<QuestId> required_completed_quests{};
	};

	struct LootEntryDefinition
	{
		std::uint32_t entry_id{};
		LootEntryType type{LootEntryType::Nothing};
		ItemId item_id{};
		CurrencyId currency_id{};
		LootTableId nested_table_id{};
		std::uint32_t minimum_quantity{};
		std::uint32_t maximum_quantity{};
		double selection_weight{};
		bool unique_within_roll{};
		LootConditionDefinition conditions{};
	};

	struct LootGroupDefinition
	{
		std::uint16_t group_id{};
		std::uint16_t draw_count{1};
		bool allow_duplicate_entries{};
		std::vector<LootEntryDefinition> entries{};
	};

	struct LootTableDefinition
	{
		SchemaMetadata metadata{};
		LootTableId id{};
		std::string name{};
		LootOwnership ownership{LootOwnership::Personal};
		std::uint32_t lifetime_ms{};
		std::vector<LootGroupDefinition> groups{};
	};

	struct LootItemState
	{
		std::uint32_t loot_entry_instance_id{};
		ItemId item_id{};
		std::uint32_t quantity{};
		LootEntryState state{LootEntryState::Available};
		CharacterId reserved_for_character_id{};
	};

	struct LootCurrencyState
	{
		std::uint32_t loot_entry_instance_id{};
		CurrencyId currency_id{};
		std::int64_t amount{};
		LootEntryState state{LootEntryState::Available};
		CharacterId reserved_for_character_id{};
	};

	struct LootInstanceState
	{
		LootInstanceId loot_instance_id{};
		LootTableId loot_table_id{};
		EntityRef source{};
		LootOwnership ownership{LootOwnership::Personal};
		std::vector<CharacterId> eligible_characters{};
		std::vector<LootItemState> items{};
		std::vector<LootCurrencyState> currencies{};
		TimestampMs created_at_ms{};
		TimestampMs expires_at_ms{};
		std::uint64_t revision{};
	};

	// Static NPC and shop definitions plus runtime state.

	struct NpcDefinition
	{
		SchemaMetadata metadata{};
		NpcId id{};
		std::string name{};
		std::string title{};
		std::string appearance_asset_key{};
		FactionId faction_id{};
		std::vector<NpcRole> roles{};
		DialogueId default_dialogue_id{};
		ShopId shop_id{};
		std::vector<QuestId> offered_quests{};
		std::vector<QuestId> turn_in_quests{};
		double interaction_range_centimeters{};
	};

	struct NpcInstanceState
	{
		EntityId entity_id{};
		NpcId definition_id{};
		WorldPosition world_position{};
		bool interaction_enabled{};
		std::uint64_t revision{};
	};

	struct ShopPriceDefinition
	{
		CurrencyId currency_id{};
		std::int64_t amount{};
	};

	struct ShopOfferRequirementDefinition
	{
		std::uint32_t minimum_character_level{};
		FactionId required_faction{};
		std::int32_t minimum_faction_reputation{};
		std::vector<QuestId> required_completed_quests{};
	};

	struct ShopOfferDefinition
	{
		ShopOfferId id{};
		ItemId item_id{};
		std::uint32_t item_quantity{1};
		std::vector<ShopPriceDefinition> price{};
		std::uint32_t stock_limit{};
		std::uint32_t purchase_limit_per_character{};
		ShopRestockPolicy restock_policy{ShopRestockPolicy::Unlimited};
		std::uint32_t restock_interval_ms{};
		std::uint32_t restock_quantity{};
		ShopOfferRequirementDefinition requirements{};
	};

	struct ShopDefinition
	{
		SchemaMetadata metadata{};
		ShopId id{};
		std::string name{};
		std::vector<ShopOfferDefinition> offers{};
		bool buys_items{};
		double sell_price_multiplier{1.0};
	};

	struct ShopOfferState
	{
		ShopOfferId offer_id{};
		std::uint32_t remaining_stock{};
		TimestampMs next_restock_at_ms{};
	};

	struct ShopState
	{
		ShopId shop_id{};
		std::vector<ShopOfferState> offers{};
		std::uint64_t revision{};
	};

	struct ShopOfferPurchaseLedgerEntryState
	{
		ShopId shop_id{};
		ShopOfferId offer_id{};
		std::uint32_t purchased_quantity{};
		TimestampMs window_started_at_ms{};
		TimestampMs next_reset_at_ms{};
	};

	// Purchase limits are character-specific and persist independently from
	// global shop stock/restock state.
	struct ShopPurchaseLedgerState
	{
		CharacterId character_id{};
		std::uint64_t revision{};
		std::vector<ShopOfferPurchaseLedgerEntryState> entries{};
	};

	// Client commands express interaction intent only. The client cannot submit
	// loot rolls, prices, stock, eligibility, or authoritative rewards.

	struct OpenLootCommand
	{
		LootInstanceId loot_instance_id{};
	};

	struct ClaimLootCommand
	{
		LootInstanceId loot_instance_id{};
		std::vector<std::uint32_t> loot_entry_instance_ids{};
	};

	struct OpenShopCommand
	{
		EntityId npc_entity_id{};
	};

	struct BuyShopOfferCommand
	{
		EntityId npc_entity_id{};
		ShopOfferId offer_id{};
		std::uint32_t quantity{};
	};

	struct SellItemCommand
	{
		EntityId npc_entity_id{};
		ItemInstanceId item_instance_id{};
		std::uint32_t quantity{};
	};

	// A revision is engaged when the corresponding aggregate is authoritative
	// for the result (read or mutation). Each optional snapshot requires an
	// equal matching revision and lets clients replace local state instead of
	// reconstructing it from deltas or reward IDs.
	struct WorldResultRevisions
	{
		std::optional<std::uint64_t> loot_revision{};
		std::optional<std::uint64_t> shop_revision{};
		std::optional<std::uint64_t> shop_purchase_ledger_revision{};
		std::optional<std::uint64_t> item_registry_revision{};
		std::optional<std::uint64_t> character_inventory_revision{};
		std::optional<std::uint64_t> character_wallet_revision{};
		std::optional<std::uint64_t> account_wallet_revision{};
		std::optional<std::uint64_t> quest_journal_revision{};
	};

	struct OpenLootResult
	{
		RequestId request_id{};
		WorldCommandResultCode code{WorldCommandResultCode::Uninitialized};
		std::string message_key{};
		WorldResultRevisions revisions{};
		std::optional<LootInstanceState> loot{};
	};

	struct ClaimLootResult
	{
		RequestId request_id{};
		WorldCommandResultCode code{WorldCommandResultCode::Uninitialized};
		std::string message_key{};
		std::vector<ItemInstanceId> created_item_instance_ids{};
		std::vector<CurrencyId> changed_currency_ids{};
		WorldResultRevisions revisions{};
		std::optional<LootInstanceState> remaining_loot{};
		std::optional<ItemInstanceRegistryState> item_registry{};
		std::optional<CharacterInventoryState> character_inventory{};
		std::optional<CharacterWalletState> character_wallet{};
		std::optional<AccountWalletState> account_wallet{};
		std::optional<QuestJournalState> quest_journal{};
	};

	struct OpenShopResult
	{
		RequestId request_id{};
		WorldCommandResultCode code{WorldCommandResultCode::Uninitialized};
		std::string message_key{};
		ShopId shop_id{};
		WorldResultRevisions revisions{};
		std::optional<ShopState> shop_state{};
		std::optional<ShopPurchaseLedgerState> purchase_ledger{};
	};

	struct ShopTransactionResult
	{
		RequestId request_id{};
		WorldCommandResultCode code{WorldCommandResultCode::Uninitialized};
		std::string message_key{};
		std::vector<ItemInstanceId> created_item_instance_ids{};
		std::vector<ItemInstanceId> changed_item_instance_ids{};
		std::vector<CurrencyId> changed_currency_ids{};
		WorldResultRevisions revisions{};
		std::optional<ShopState> shop_state{};
		std::optional<ShopPurchaseLedgerState> purchase_ledger{};
		std::optional<ItemInstanceRegistryState> item_registry{};
		std::optional<CharacterInventoryState> character_inventory{};
		std::optional<CharacterWalletState> character_wallet{};
		std::optional<AccountWalletState> account_wallet{};
		std::optional<QuestJournalState> quest_journal{};
	};
}
