#pragma once

#include "CommonTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mmo
{
	enum class HitOutcome : std::uint8_t
	{
		Uninitialized = 0,
		Hit = 1,
		Critical = 2,
		Miss = 3,
		Dodge = 4,
		Parry = 5,
		Block = 6,
		Resist = 7,
		Immune = 8,
		Absorb = 9,
		Evade = 10
	};

	enum class StatusEffectKind : std::uint8_t
	{
		Buff = 0,
		Debuff = 1,
		Aura = 2,
		Passive = 3
	};

	enum class StatusEffectStackRule : std::uint8_t
	{
		Independent = 0,
		RefreshDuration = 1,
		AddStack = 2,
		Replace = 3,
		KeepStrongest = 4
	};

	enum class StatusEffectLifecycle : std::uint8_t
	{
		Inactive = 0,
		Active = 1,
		Expired = 2,
		Removed = 3
	};

	enum class StatusEffectRemovalReason : std::uint8_t
	{
		Expired = 0,
		Dispelled = 1,
		Consumed = 2,
		Replaced = 3,
		Death = 4,
		SourceRemoved = 5,
		Scripted = 6
	};

	enum class DispelType : std::uint8_t
	{
		None = 0,
		Magic = 1,
		Curse = 2,
		Disease = 3,
		Poison = 4,
		Enrage = 5,
		Bleed = 6
	};

	// Static combat configuration.
	struct AttributeModifierDefinition
	{
		AttributeType attribute{AttributeType::Strength};
		ModifierOperation operation{ModifierOperation::AddFlat};
		double value{};
	};

	struct StatusEffectDefinition
	{
		SchemaMetadata metadata{};
		StatusEffectId effect_id{};
		std::string code{};
		std::string display_name{};
		StatusEffectKind kind{StatusEffectKind::Buff};
		StatusEffectStackRule stack_rule{StatusEffectStackRule::RefreshDuration};
		DispelType dispel_type{DispelType::None};
		std::uint16_t maximum_stacks{1};
		std::uint32_t duration_ms{};
		std::uint32_t tick_interval_ms{};
		std::vector<AttributeModifierDefinition> attribute_modifiers{};
	};

	// Server-owned runtime instances and state.
	struct StatusEffectInstance
	{
		EffectInstanceId instance_id{};
		StatusEffectId effect_id{};
		EntityRef source{};
		EntityRef target{};
		std::uint16_t stack_count{1};
		StatusEffectLifecycle lifecycle{StatusEffectLifecycle::Inactive};
		TimestampMs applied_at_ms{};
		TimestampMs expires_at_ms{};
		TimestampMs next_tick_at_ms{};
	};

	struct ThreatEntryState
	{
		EntityRef source{};
		double threat{};
		TimestampMs updated_at_ms{};
	};

	struct ThreatTableState
	{
		EntityRef owner{};
		EntityRef current_target{};
		std::vector<ThreatEntryState> entries{};
		std::uint64_t revision{};
	};

	// Authoritative server calculation results.
	struct DamageResult
	{
		CastId cast_id{};
		SkillId skill_id{};
		EntityRef source{};
		EntityRef target{};
		DamageType damage_type{DamageType::Physical};
		HitOutcome hit_outcome{HitOutcome::Uninitialized};
		double attempted_amount{};
		double mitigated_amount{};
		double absorbed_amount{};
		double blocked_amount{};
		double effective_amount{};
		double target_health_after{};
		bool lethal{};
		TimestampMs occurred_at_ms{};
	};

	struct HealingResult
	{
		CastId cast_id{};
		SkillId skill_id{};
		EntityRef source{};
		EntityRef target{};
		double attempted_amount{};
		double effective_amount{};
		double overheal_amount{};
		double target_health_after{};
		bool critical{};
		TimestampMs occurred_at_ms{};
	};

	// Server events are broadcast after authoritative state has changed.
	struct DamageEvent
	{
		std::uint64_t event_sequence{};
		DamageResult result{};
	};

	struct HealingEvent
	{
		std::uint64_t event_sequence{};
		HealingResult result{};
	};

	struct StatusEffectAppliedEvent
	{
		std::uint64_t event_sequence{};
		StatusEffectInstance instance{};
	};

	struct StatusEffectRemovedEvent
	{
		std::uint64_t event_sequence{};
		EffectInstanceId instance_id{};
		StatusEffectId effect_id{};
		EntityRef target{};
		StatusEffectRemovalReason reason{StatusEffectRemovalReason::Expired};
		TimestampMs occurred_at_ms{};
	};

	struct ThreatChangedEvent
	{
		std::uint64_t event_sequence{};
		EntityRef owner{};
		EntityRef source{};
		double delta{};
		double total{};
		TimestampMs occurred_at_ms{};
	};
}
