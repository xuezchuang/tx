#pragma once

#include "ProtocolTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mmo
{
	enum class SkillCategory : std::uint8_t
	{
		Active = 0,
		Passive = 1,
		Toggle = 2
	};

	enum class SkillTargetMode : std::uint8_t
	{
		None = 0,
		Self = 1,
		SingleEntity = 2,
		GroundPoint = 3,
		Direction = 4,
		AreaAroundSelf = 5,
		AreaAroundTarget = 6
	};

	enum class SkillCastMode : std::uint8_t
	{
		Instant = 0,
		Timed = 1,
		Channeled = 2,
		Charged = 3
	};

	enum class SkillCostMode : std::uint8_t
	{
		Flat = 0,
		PercentCurrent = 1,
		PercentMaximum = 2
	};

	enum class SkillEffectType : std::uint8_t
	{
		Unknown = 0,
		Damage = 1,
		Heal = 2,
		ApplyStatus = 3,
		RemoveStatus = 4,
		ModifyResource = 5,
		Dispel = 6,
		Teleport = 7,
		Summon = 8,
		ModifyThreat = 9,
		ModifyAttribute = 10,
		PeriodicDamage = 11,
		PeriodicResource = 12,
		GrantImmunity = 13,
		AutoAttack = 14
	};

	enum class SkillEffectTrigger : std::uint8_t
	{
		OnCastComplete = 0,
		OnHit = 1,
		EachTick = 2,
		OnBasicAttack = 3,
		OnLearn = 4,
		WhileEquipped = 5,
		OnDamageTaken = 6
	};

	enum class SkillCastPhase : std::uint8_t
	{
		Uninitialized = 0,
		Requested = 1,
		Casting = 2,
		Channeling = 3,
		Completed = 4,
		Interrupted = 5,
		Cancelled = 6,
		Rejected = 7
	};

	enum class SkillCastFailureReason : std::uint8_t
	{
		Uninitialized = 0,
		None = 1,
		UnknownSkill = 2,
		NotLearned = 3,
		CasterDead = 4,
		CasterControlled = 5,
		InvalidTarget = 6,
		WrongTargetRelation = 7,
		TargetOutOfRange = 8,
		TargetNotVisible = 9,
		InsufficientResource = 10,
		OnCooldown = 11,
		GlobalCooldown = 12,
		PrerequisiteNotMet = 13,
		Interrupted = 14,
		Cancelled = 15,
		ServerBusy = 16,
		SessionUnavailable = 17,
		DataNotConfirmed = 18
	};

	// Static skill configuration.
	struct SkillCostDefinition
	{
		ResourceType resource{ResourceType::Mana};
		SkillCostMode mode{SkillCostMode::Flat};
		double amount{};
	};

	struct RequiredSkillDefinition
	{
		SkillId skill_id{};
		std::uint16_t minimum_level{1};
	};

	struct SkillPrerequisiteDefinition
	{
		std::uint16_t minimum_character_level{1};
		std::vector<ClassId> allowed_classes{};
		std::vector<RaceId> allowed_races{};
		FactionId required_faction_id{};
		QuestId required_quest_id{};
		std::vector<RequiredSkillDefinition> required_skills{};
		// Item-definition tag such as weapon.sword or weapon.sword_box.
		std::string required_weapon_tag{};
	};

	struct SkillEffectDefinition
	{
		std::uint16_t effect_index{};
		SkillEffectType type{SkillEffectType::Unknown};
		SkillEffectTrigger trigger{SkillEffectTrigger::OnCastComplete};
		TargetRelation target_relation{TargetRelation::Any};
		DamageType damage_type{DamageType::Physical};
		StatusEffectId status_effect_id{};
		ResourceType resource_type{ResourceType::Health};
		double base_value{};
		double minimum_value{};
		double maximum_value{};
		double secondary_value{};
		double attribute_coefficient{};
		// Probability in [0, 1].
		double chance{1.0};
		std::uint16_t status_level{};
		std::int32_t status_hit_rating{};
		double radius_centimeters{};
		std::uint16_t maximum_targets{1};
		std::uint32_t duration_ms{};
		std::uint32_t interval_ms{};
		std::uint16_t tick_count{};
		std::uint16_t dispel_count{};
	};

	struct SkillLevelDefinition
	{
		std::uint16_t level{1};
		std::uint16_t required_character_level{1};
		std::uint32_t cast_time_ms{};
		std::uint32_t channel_tick_ms{};
		std::uint32_t cooldown_ms{};
		std::uint32_t global_cooldown_ms{};
		std::uint16_t maximum_charges{1};
		std::uint32_t charge_recovery_ms{};
		double minimum_range_centimeters{};
		double maximum_range_centimeters{};
		std::vector<SkillCostDefinition> costs{};
		std::vector<SkillEffectDefinition> effects{};
	};

	struct SkillDefinition
	{
		SchemaMetadata metadata{};
		SkillId skill_id{};
		std::string code{};
		std::string display_name{};
		std::string description{};
		SkillCategory category{SkillCategory::Active};
		SkillTargetMode target_mode{SkillTargetMode::SingleEntity};
		SkillCastMode cast_mode{SkillCastMode::Instant};
		TargetRelation target_relation{TargetRelation::Hostile};
		CooldownGroupId cooldown_group_id{};
		std::string exclusive_group{};
		SkillPrerequisiteDefinition prerequisite{};
		std::vector<SkillLevelDefinition> levels{};
	};

	// Persisted and server-owned runtime state.
	struct LearnedSkillState
	{
		SkillId skill_id{};
		std::uint16_t level{1};
		TimestampMs learned_at_ms{};
	};

	struct SkillBookState
	{
		CharacterId character_id{};
		std::vector<LearnedSkillState> learned_skills{};
		std::uint64_t revision{};
	};

	struct SkillCooldownState
	{
		SkillId skill_id{};
		CooldownGroupId cooldown_group_id{};
		std::uint16_t available_charges{};
		std::uint16_t maximum_charges{1};
		TimestampMs ready_at_ms{};
		TimestampMs next_charge_at_ms{};
	};

	struct GlobalCooldownState
	{
		CharacterId character_id{};
		TimestampMs ready_at_ms{};
		std::uint64_t revision{};
	};

	struct SkillCastInstance
	{
		CastId cast_id{};
		RequestId request_id{};
		EntityRef caster{};
		SkillId skill_id{};
		std::uint16_t skill_level{1};
		TargetSpec target{};
		SkillCastPhase phase{SkillCastPhase::Uninitialized};
		TimestampMs started_at_ms{};
		TimestampMs completes_at_ms{};
		TimestampMs next_channel_tick_at_ms{};
	};

	// Client commands contain intent only. Damage and healing are server results.
	struct SkillCastCommand
	{
		SkillId skill_id{};
		TargetSpec target{};
	};

	struct CancelSkillCastCommand
	{
		CastId cast_id{};
	};

	// Authoritative server response to a cast command.
	struct SkillCastResult
	{
		RequestId request_id{};
		CastId cast_id{};
		EntityRef caster{};
		SkillId skill_id{};
		TargetSpec authoritative_target{};
		SkillCastPhase phase{SkillCastPhase::Rejected};
		SkillCastFailureReason failure_reason{SkillCastFailureReason::Uninitialized};
		TimestampMs started_at_ms{};
		TimestampMs completes_at_ms{};
		TimestampMs server_timestamp_ms{};
		TimestampMs skill_ready_at_ms{};
		TimestampMs global_ready_at_ms{};
		std::int32_t remaining_skill_energy{};
	};

	struct SkillCastEvent
	{
		std::uint64_t event_sequence{};
		SkillCastInstance instance{};
		SkillCastFailureReason end_reason{SkillCastFailureReason::None};
		TimestampMs occurred_at_ms{};
	};
}
