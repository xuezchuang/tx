#pragma once

// Canonical quest definitions, journal state, commands, and results.
// Quest rewards and progress are calculated and granted by the server.

#include "CharacterTypes.h"
#include "ItemTypes.h"
#include "ProtocolTypes.h"
#include "SkillTypes.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mmo
{
	enum class QuestRepeatType : std::uint8_t
	{
		Once = 0,
		Unlimited = 1,
		Daily = 2,
		Weekly = 3,
		Seasonal = 4,
		Cooldown = 5
	};

	enum class QuestObjectiveType : std::uint8_t
	{
		KillMonster = 0,
		CollectItem = 1,
		TalkToNpc = 2,
		InteractWithNpc = 3,
		ExploreZone = 4,
		UseItem = 5,
		CastSkill = 6,
		EscortNpc = 7,
		DefendNpc = 8,
		GainCurrency = 9,
		CustomEvent = 10
	};

	enum class QuestCreditPolicy : std::uint8_t
	{
		Personal = 0,
		NearbyParty = 1,
		Party = 2,
		Raid = 3
	};

	enum class QuestStatus : std::uint8_t
	{
		Unavailable = 0,
		Available = 1,
		Active = 2,
		ReadyToTurnIn = 3,
		Completed = 4,
		Failed = 5,
		Abandoned = 6,
		Expired = 7
	};

	enum class QuestCommandResultCode : std::uint16_t
	{
		Uninitialized = 0,
		Success = 1,
		InvalidRequest = 2,
		CharacterNotFound = 3,
		QuestNotFound = 4,
		QuestUnavailable = 5,
		QuestAlreadyActive = 6,
		QuestAlreadyCompleted = 7,
		PrerequisiteNotMet = 8,
		LevelRequirementNotMet = 9,
		ClassRequirementNotMet = 10,
		RaceRequirementNotMet = 11,
		FactionRequirementNotMet = 12,
		JournalFull = 13,
		InvalidQuestGiver = 14,
		QuestNotActive = 15,
		ObjectivesIncomplete = 16,
		InvalidTurnInNpc = 17,
		InvalidRewardSelection = 18,
		InventoryFull = 19,
		RepeatLimitReached = 20,
		QuestExpired = 21,
		Conflict = 22,
		RateLimited = 23,
		InternalError = 255
	};

	// Static definitions.

	struct QuestPrerequisiteDefinition
	{
		std::vector<QuestId> all_completed_quests{};
		std::vector<QuestId> any_completed_quests{};
		std::uint32_t minimum_character_level{};
		std::uint32_t maximum_character_level{};
		std::vector<ClassId> allowed_classes{};
		std::vector<RaceId> allowed_races{};
		FactionId required_faction{};
		std::int32_t minimum_faction_reputation{};
		std::vector<ItemId> required_items{};
	};

	struct QuestRepeatDefinition
	{
		QuestRepeatType type{QuestRepeatType::Once};
		std::uint32_t cooldown_ms{};
		std::uint32_t maximum_completions{};
	};

	struct QuestObjectiveDefinition
	{
		std::uint16_t objective_id{};
		QuestObjectiveType type{QuestObjectiveType::KillMonster};
		std::string description{};
		std::uint32_t required_count{1};
		QuestCreditPolicy credit_policy{QuestCreditPolicy::Personal};
		MonsterId monster_id{};
		ItemId item_id{};
		NpcId npc_id{};
		ZoneId zone_id{};
		SkillId skill_id{};
		CurrencyId currency_id{};
		std::string custom_event_key{};
		bool optional{};
	};

	struct QuestItemRewardDefinition
	{
		ItemId item_id{};
		std::uint32_t quantity{1};
	};

	struct QuestCurrencyRewardDefinition
	{
		CurrencyId currency_id{};
		std::int64_t amount{};
	};

	struct QuestReputationRewardDefinition
	{
		FactionId faction_id{};
		std::int32_t amount{};
	};

	struct QuestRewardDefinition
	{
		std::uint64_t experience{};
		std::vector<QuestCurrencyRewardDefinition> currencies{};
		std::vector<QuestItemRewardDefinition> guaranteed_items{};
		std::vector<QuestItemRewardDefinition> choice_items{};
		std::uint8_t choice_count{};
		std::vector<QuestReputationRewardDefinition> reputation{};
		std::vector<SkillId> learned_skills{};
	};

	struct QuestDefinition
	{
		SchemaMetadata metadata{};
		QuestId id{};
		std::string title{};
		std::string summary{};
		std::string description{};
		std::string completion_text{};
		std::uint32_t quest_level{};
		std::uint32_t suggested_party_size{1};
		NpcId giver_npc_id{};
		NpcId turn_in_npc_id{};
		MapId map_id{};
		QuestPrerequisiteDefinition prerequisites{};
		QuestRepeatDefinition repeat{};
		std::uint32_t time_limit_ms{};
		std::vector<QuestObjectiveDefinition> objectives{};
		QuestRewardDefinition rewards{};
		QuestId follow_up_quest_id{};
		bool shareable{};
	};

	// Runtime quest journal state.

	struct QuestObjectiveProgressState
	{
		std::uint16_t objective_id{};
		std::uint32_t current_count{};
		std::uint32_t required_count{};
		bool completed{};
		TimestampMs completed_at_ms{};
	};

	struct QuestState
	{
		QuestId quest_id{};
		QuestStatus status{QuestStatus::Unavailable};
		TimestampMs accepted_at_ms{};
		TimestampMs expires_at_ms{};
		TimestampMs ready_to_turn_in_at_ms{};
		std::vector<QuestObjectiveProgressState> objectives{};
		std::uint64_t revision{};
	};

	struct QuestCompletionState
	{
		QuestId quest_id{};
		std::uint32_t completion_count{};
		TimestampMs first_completed_at_ms{};
		TimestampMs last_completed_at_ms{};
		TimestampMs next_available_at_ms{};
	};

	struct QuestJournalState
	{
		CharacterId character_id{};
		std::uint64_t revision{};
		std::vector<QuestState> active_quests{};
		std::vector<QuestCompletionState> completion_history{};
	};

	struct GrantedQuestItemState
	{
		ItemId item_id{};
		std::uint32_t quantity{};
		std::vector<ItemInstanceId> created_item_instance_ids{};
	};

	struct GrantedQuestCurrencyState
	{
		CurrencyId currency_id{};
		std::int64_t amount{};
	};

	struct GrantedQuestReputationState
	{
		FactionId faction_id{};
		std::int32_t amount{};
	};

	struct GrantedQuestRewardState
	{
		std::uint64_t experience{};
		std::vector<GrantedQuestCurrencyState> currencies{};
		std::vector<GrantedQuestItemState> items{};
		std::vector<GrantedQuestReputationState> reputation{};
		std::vector<SkillId> learned_skills{};
	};

	// Client commands contain only interaction intent. The server resolves
	// eligibility, objective completion, and the actual rewards.

	struct AcceptQuestCommand
	{
		QuestId quest_id{};
		EntityId quest_giver_entity_id{};
	};

	struct AbandonQuestCommand
	{
		QuestId quest_id{};
	};

	struct TurnInQuestCommand
	{
		QuestId quest_id{};
		EntityId turn_in_npc_entity_id{};
		std::vector<std::uint16_t> selected_choice_reward_indices{};
	};

	// A revision is engaged exactly when its aggregate was changed. Optional
	// state is an authoritative replacement and requires an equal matching
	// revision; clients must not infer state from reward descriptions or from a
	// successful result code.
	struct QuestMutationRevisions
	{
		std::optional<std::uint64_t> character_revision{};
		std::optional<std::uint64_t> quest_journal_revision{};
		std::optional<std::uint64_t> item_registry_revision{};
		std::optional<std::uint64_t> character_inventory_revision{};
		std::optional<std::uint64_t> character_wallet_revision{};
		std::optional<std::uint64_t> account_wallet_revision{};
		std::optional<std::uint64_t> skill_book_revision{};
		std::optional<std::uint64_t> reputation_revision{};
	};

	struct AcceptQuestResult
	{
		RequestId request_id{};
		QuestCommandResultCode code{QuestCommandResultCode::Uninitialized};
		std::string message_key{};
		QuestMutationRevisions revisions{};
		std::optional<QuestState> accepted_quest{};
		std::optional<ItemInstanceRegistryState> item_registry{};
		std::optional<CharacterInventoryState> character_inventory{};
		std::optional<QuestJournalState> journal{};
	};

	struct AbandonQuestResult
	{
		RequestId request_id{};
		QuestCommandResultCode code{QuestCommandResultCode::Uninitialized};
		std::string message_key{};
		QuestMutationRevisions revisions{};
		std::optional<ItemInstanceRegistryState> item_registry{};
		std::optional<CharacterInventoryState> character_inventory{};
		std::optional<QuestJournalState> journal{};
	};

	struct TurnInQuestResult
	{
		RequestId request_id{};
		QuestCommandResultCode code{QuestCommandResultCode::Uninitialized};
		std::string message_key{};
		QuestMutationRevisions revisions{};
		std::optional<GrantedQuestRewardState> granted_rewards{};
		std::optional<CharacterState> character{};
		std::optional<ItemInstanceRegistryState> item_registry{};
		std::optional<CharacterInventoryState> character_inventory{};
		std::optional<CharacterWalletState> character_wallet{};
		std::optional<AccountWalletState> account_wallet{};
		std::optional<SkillBookState> skills{};
		std::optional<ReputationState> reputation{};
		std::optional<QuestJournalState> journal{};
	};
}
