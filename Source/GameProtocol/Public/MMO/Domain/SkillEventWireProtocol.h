#pragma once

#include "SkillTypes.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace mmo::skill_event_wire
{
	inline constexpr std::uint16_t SchemaVersion = 1;
	inline constexpr std::uint16_t CommandRuntimeEvents = 3020;
	inline constexpr std::uint16_t CommandRuntimeRecovery = 3021;
	inline constexpr std::size_t MaximumBatchEvents = 32;
	inline constexpr std::size_t MaximumSnapshotStatuses = 64;
	inline constexpr std::size_t RuntimeEventEntryBytes = 192;
	inline constexpr std::size_t RuntimeEventBatchHeaderBytes = 32;
	inline constexpr std::size_t RecoveryRequestBytes = 20;
	inline constexpr std::size_t StatusSnapshotEntryBytes = 64;
	inline constexpr std::size_t RecoverySnapshotHeaderBytes = 44;
	inline constexpr std::size_t MaximumEventBatchPayloadBytes =
		RuntimeEventBatchHeaderBytes + MaximumBatchEvents * RuntimeEventEntryBytes;
	inline constexpr std::size_t MaximumRecoverySnapshotPayloadBytes =
		RecoverySnapshotHeaderBytes + MaximumSnapshotStatuses * StatusSnapshotEntryBytes;
	inline constexpr std::size_t MaximumPayloadBytes = MaximumEventBatchPayloadBytes;
	inline constexpr double DirectionScale = 1'000'000.0;

	static_assert(MaximumRecoverySnapshotPayloadBytes <= MaximumPayloadBytes);
	static_assert(MaximumPayloadBytes <= std::numeric_limits<std::uint16_t>::max());

	enum class RuntimeEventType : std::uint8_t
	{
		Cast = 1,
		Damage = 2,
		Healing = 3,
		ResourceChanged = 4,
		StatusApplied = 5,
		StatusRemoved = 6,
		Teleport = 7,
		// Schema v2 only. Schema v1 validation deliberately stops at Teleport.
		CooldownChanged = 8
	};

	// These values mirror the transport-independent CombatTypes.h domain enums.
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

	enum class StatusRemovalReason : std::uint8_t
	{
		Expired = 0,
		Dispelled = 1,
		Consumed = 2,
		Replaced = 3,
		Death = 4,
		SourceRemoved = 5,
		Scripted = 6
	};

	enum class RecoveryResultCode : std::uint8_t
	{
		Success = 0,
		InvalidRequest = 1,
		VersionMismatch = 2,
		SessionUnavailable = 3,
		ServerBusy = 4,
		SequenceAhead = 5
	};

	struct RuntimeEvent
	{
		std::uint64_t sequence{};
		RuntimeEventType type{RuntimeEventType::Cast};
		SkillCastPhase cast_phase{SkillCastPhase::Uninitialized};
		SkillCastFailureReason failure_reason{SkillCastFailureReason::Uninitialized};
		DamageType damage_type{DamageType::Physical};
		HitOutcome hit_outcome{HitOutcome::Uninitialized};
		ResourceType resource_type{ResourceType::Health};
		StatusRemovalReason status_removal_reason{StatusRemovalReason::Expired};
		bool flag{}; // Damage: lethal. Healing: critical. Zero for all other types.
		EntityKind source_entity_kind{EntityKind::Unknown};
		EntityKind target_entity_kind{EntityKind::Unknown};
		TimestampMs occurred_at_ms{};
		EntityId source_entity_id{};
		EntityId target_entity_id{};
		CastId cast_id{};
		RequestId request_id{};
		SkillId skill_id{};
		std::uint16_t skill_level{};
		TargetSpec target{};
		EffectInstanceId status_instance_id{};
		StatusEffectId status_effect_id{};
		std::uint16_t status_stack_count{};
		std::uint16_t status_level{};
		TimestampMs status_expires_at_ms{};
		TimestampMs status_next_tick_at_ms{};
		double attempted_amount{};
		double mitigated_amount{};
		double absorbed_amount{};
		double blocked_amount{};
		double effective_amount{};
		double overheal_amount{};
		double value_after{};
	};

	struct RuntimeEventBatch
	{
		std::uint64_t first_sequence{};
		std::uint64_t latest_sequence{};
		TimestampMs server_timestamp_ms{};
		std::vector<RuntimeEvent> events{};
	};

	struct RecoveryRequest
	{
		RequestId request_id{};
		std::uint64_t last_applied_sequence{};
	};

	struct StatusSnapshotEntry
	{
		EffectInstanceId status_instance_id{};
		StatusEffectId status_effect_id{};
		EntityKind source_entity_kind{EntityKind::Unknown};
		EntityKind target_entity_kind{EntityKind::Unknown};
		std::uint16_t status_level{};
		EntityId source_entity_id{};
		EntityId target_entity_id{};
		std::uint16_t stack_count{};
		TimestampMs applied_at_ms{};
		TimestampMs expires_at_ms{};
		TimestampMs next_tick_at_ms{};
	};

	// On success, the client clears its local status collection, replaces it with
	// statuses, applies remaining_skill_energy, and advances to latest_sequence.
	// baseline_sequence is the oldest sequence still retained by the server; both
	// sequence fields are zero before the first runtime event.
	struct RecoverySnapshot
	{
		RecoveryResultCode code{RecoveryResultCode::InvalidRequest};
		RequestId request_id{};
		std::uint64_t baseline_sequence{};
		std::uint64_t latest_sequence{};
		TimestampMs server_timestamp_ms{};
		std::int32_t remaining_skill_energy{};
		std::vector<StatusSnapshotEntry> statuses{};

		[[nodiscard]] bool succeeded() const noexcept
		{
			return code == RecoveryResultCode::Success;
		}
	};

	namespace detail
	{
		inline void append_u16(std::vector<std::uint8_t>& output, const std::uint16_t value)
		{
			output.push_back(static_cast<std::uint8_t>(value));
			output.push_back(static_cast<std::uint8_t>(value >> 8u));
		}

		inline void append_u32(std::vector<std::uint8_t>& output, const std::uint32_t value)
		{
			for (std::uint32_t shift = 0; shift < 32; shift += 8)
				output.push_back(static_cast<std::uint8_t>(value >> shift));
		}

		inline void append_u64(std::vector<std::uint8_t>& output, const std::uint64_t value)
		{
			for (std::uint32_t shift = 0; shift < 64; shift += 8)
				output.push_back(static_cast<std::uint8_t>(value >> shift));
		}

		inline void append_f64(std::vector<std::uint8_t>& output, const double value)
		{
			append_u64(output, std::bit_cast<std::uint64_t>(value));
		}

		inline bool read_u16(std::span<const std::uint8_t> input,
			std::size_t& offset, std::uint16_t& value)
		{
			if (offset + 2 > input.size()) return false;
			value = static_cast<std::uint16_t>(input[offset])
				| static_cast<std::uint16_t>(input[offset + 1]) << 8u;
			offset += 2;
			return true;
		}

		inline bool read_u32(std::span<const std::uint8_t> input,
			std::size_t& offset, std::uint32_t& value)
		{
			if (offset + 4 > input.size()) return false;
			value = 0;
			for (std::uint32_t shift = 0; shift < 32; shift += 8)
				value |= static_cast<std::uint32_t>(input[offset++]) << shift;
			return true;
		}

		inline bool read_u64(std::span<const std::uint8_t> input,
			std::size_t& offset, std::uint64_t& value)
		{
			if (offset + 8 > input.size()) return false;
			value = 0;
			for (std::uint32_t shift = 0; shift < 64; shift += 8)
				value |= static_cast<std::uint64_t>(input[offset++]) << shift;
			return true;
		}

		inline bool read_f64(std::span<const std::uint8_t> input,
			std::size_t& offset, double& value)
		{
			std::uint64_t bits = 0;
			if (!read_u64(input, offset, bits)) return false;
			value = std::bit_cast<double>(bits);
			return true;
		}

		inline bool to_i32(const double value, const double scale, std::int32_t& output)
		{
			if (!std::isfinite(value)) return false;
			const double scaled = std::round(value * scale);
			if (scaled < static_cast<double>(std::numeric_limits<std::int32_t>::min())
				|| scaled > static_cast<double>(std::numeric_limits<std::int32_t>::max()))
				return false;
			output = static_cast<std::int32_t>(scaled);
			return true;
		}

		inline bool is_canonical_number(const double value)
		{
			return std::isfinite(value) && (value != 0.0 || !std::signbit(value));
		}

		inline bool is_zero_number(const double value)
		{
			return std::bit_cast<std::uint64_t>(value) == 0;
		}

		inline bool is_valid_entity_kind(const EntityKind value)
		{
			return value >= EntityKind::Player && value <= EntityKind::Projectile;
		}

		inline bool is_valid_entity_ref(const EntityId id, const EntityKind kind)
		{
			return id.isValid() && is_valid_entity_kind(kind);
		}

		inline bool is_zero_entity_ref(const EntityId id, const EntityKind kind)
		{
			return !id.isValid() && kind == EntityKind::Unknown;
		}

		inline bool is_optional_entity_ref(const EntityId id, const EntityKind kind)
		{
			return is_zero_entity_ref(id, kind) || is_valid_entity_ref(id, kind);
		}

		inline bool vector_is_zero(const Vector3& value)
		{
			return is_zero_number(value.x) && is_zero_number(value.y)
				&& is_zero_number(value.z);
		}

		inline bool target_is_valid(const TargetSpec& target)
		{
			if (target.kind < TargetKind::None || target.kind > TargetKind::Direction)
				return false;
			std::int32_t encoded_values[6]{};
			if (!to_i32(target.position_centimeters.x, 1.0, encoded_values[0])
				|| !to_i32(target.position_centimeters.y, 1.0, encoded_values[1])
				|| !to_i32(target.position_centimeters.z, 1.0, encoded_values[2])
				|| !to_i32(target.direction.x, DirectionScale, encoded_values[3])
				|| !to_i32(target.direction.y, DirectionScale, encoded_values[4])
				|| !to_i32(target.direction.z, DirectionScale, encoded_values[5]))
				return false;
			const bool zero_entity = is_zero_entity_ref(target.entity.id, target.entity.kind);
			const bool zero_position = vector_is_zero(target.position_centimeters);
			const bool zero_direction = vector_is_zero(target.direction);
			switch (target.kind)
			{
			case TargetKind::None:
			case TargetKind::Self:
				return zero_entity && zero_position && zero_direction;
			case TargetKind::Entity:
				return is_valid_entity_ref(target.entity.id, target.entity.kind)
					&& zero_position && zero_direction;
			case TargetKind::GroundPoint:
				return zero_entity && zero_direction;
			case TargetKind::Direction:
				return zero_entity && zero_position
					&& (encoded_values[3] != 0 || encoded_values[4] != 0
						|| encoded_values[5] != 0);
			}
			return false;
		}

		inline bool target_is_zero(const TargetSpec& target)
		{
			return target.kind == TargetKind::None
				&& is_zero_entity_ref(target.entity.id, target.entity.kind)
				&& vector_is_zero(target.position_centimeters)
				&& vector_is_zero(target.direction);
		}

		inline void append_target(std::vector<std::uint8_t>& output, const TargetSpec& target)
		{
			std::int32_t values[6]{};
			(void)to_i32(target.position_centimeters.x, 1.0, values[0]);
			(void)to_i32(target.position_centimeters.y, 1.0, values[1]);
			(void)to_i32(target.position_centimeters.z, 1.0, values[2]);
			(void)to_i32(target.direction.x, DirectionScale, values[3]);
			(void)to_i32(target.direction.y, DirectionScale, values[4]);
			(void)to_i32(target.direction.z, DirectionScale, values[5]);
			output.push_back(static_cast<std::uint8_t>(target.kind));
			output.push_back(static_cast<std::uint8_t>(target.entity.kind));
			append_u16(output, 0);
			append_u64(output, target.entity.id.value);
			for (const std::int32_t value : values)
				append_u32(output, static_cast<std::uint32_t>(value));
		}

		inline bool read_target(std::span<const std::uint8_t> input,
			std::size_t& offset, TargetSpec& target)
		{
			if (offset + 2 > input.size()) return false;
			const std::uint8_t kind = input[offset++];
			const std::uint8_t entity_kind = input[offset++];
			std::uint16_t reserved = 0;
			std::uint64_t entity_id = 0;
			std::uint32_t values[6]{};
			if (!read_u16(input, offset, reserved) || reserved != 0
				|| !read_u64(input, offset, entity_id)) return false;
			for (std::uint32_t& value : values)
				if (!read_u32(input, offset, value)) return false;
			target = {};
			target.kind = static_cast<TargetKind>(kind);
			target.entity.kind = static_cast<EntityKind>(entity_kind);
			target.entity.id = EntityId{entity_id};
			target.position_centimeters = {
				static_cast<double>(static_cast<std::int32_t>(values[0])),
				static_cast<double>(static_cast<std::int32_t>(values[1])),
				static_cast<double>(static_cast<std::int32_t>(values[2]))};
			target.direction = {
				static_cast<double>(static_cast<std::int32_t>(values[3])) / DirectionScale,
				static_cast<double>(static_cast<std::int32_t>(values[4])) / DirectionScale,
				static_cast<double>(static_cast<std::int32_t>(values[5])) / DirectionScale};
			return target_is_valid(target);
		}

		inline bool is_valid_resource_type(const ResourceType value)
		{
			return value <= ResourceType::Chi || value == ResourceType::Custom;
		}

		inline bool is_valid_damage_type(const DamageType value)
		{
			return value <= DamageType::TrueDamage;
		}

		inline bool is_valid_hit_outcome(const HitOutcome value)
		{
			return value >= HitOutcome::Hit && value <= HitOutcome::Evade;
		}

		inline bool is_valid_removal_reason(const StatusRemovalReason value)
		{
			return value <= StatusRemovalReason::Scripted;
		}

		inline bool cast_phase_and_reason_match(
			const SkillCastPhase phase, const SkillCastFailureReason reason)
		{
			if (phase < SkillCastPhase::Requested || phase > SkillCastPhase::Rejected
				|| reason < SkillCastFailureReason::None
				|| reason > SkillCastFailureReason::DataNotConfirmed) return false;
			if (phase == SkillCastPhase::Interrupted)
				return reason == SkillCastFailureReason::Interrupted;
			if (phase == SkillCastPhase::Cancelled)
				return reason == SkillCastFailureReason::Cancelled;
			if (phase != SkillCastPhase::Rejected)
				return reason == SkillCastFailureReason::None;
			return reason >= SkillCastFailureReason::UnknownSkill
				&& reason != SkillCastFailureReason::Interrupted
				&& reason != SkillCastFailureReason::Cancelled;
		}

		inline bool status_fields_are_zero(const RuntimeEvent& event)
		{
			return !event.status_instance_id.isValid()
				&& !event.status_effect_id.isValid()
				&& event.status_stack_count == 0 && event.status_level == 0
				&& event.status_expires_at_ms == 0 && event.status_next_tick_at_ms == 0;
		}

		inline bool amounts_are_canonical(const RuntimeEvent& event)
		{
			return is_canonical_number(event.attempted_amount)
				&& is_canonical_number(event.mitigated_amount)
				&& is_canonical_number(event.absorbed_amount)
				&& is_canonical_number(event.blocked_amount)
				&& is_canonical_number(event.effective_amount)
				&& is_canonical_number(event.overheal_amount)
				&& is_canonical_number(event.value_after);
		}

		inline bool amounts_are_zero(const RuntimeEvent& event)
		{
			return is_zero_number(event.attempted_amount)
				&& is_zero_number(event.mitigated_amount)
				&& is_zero_number(event.absorbed_amount)
				&& is_zero_number(event.blocked_amount)
				&& is_zero_number(event.effective_amount)
				&& is_zero_number(event.overheal_amount)
				&& is_zero_number(event.value_after);
		}

		inline bool common_unused_enums_are_zero(const RuntimeEvent& event)
		{
			return event.cast_phase == SkillCastPhase::Uninitialized
				&& event.failure_reason == SkillCastFailureReason::Uninitialized;
		}

		inline bool combat_unused_enums_are_zero(const RuntimeEvent& event)
		{
			return event.damage_type == DamageType::Physical
				&& event.hit_outcome == HitOutcome::Uninitialized
				&& event.resource_type == ResourceType::Health
				&& event.status_removal_reason == StatusRemovalReason::Expired;
		}

		inline bool ids_for_skill_effect_are_valid(const RuntimeEvent& event)
		{
			return event.cast_id.isValid() && event.skill_id.isValid()
				&& event.skill_level != 0
				&& is_valid_entity_ref(event.source_entity_id, event.source_entity_kind)
				&& is_valid_entity_ref(event.target_entity_id, event.target_entity_kind)
				&& !event.request_id.isValid();
		}

		inline bool status_times_are_valid(const TimestampMs applied_at_ms,
			const TimestampMs expires_at_ms, const TimestampMs next_tick_at_ms)
		{
			return applied_at_ms >= 0 && expires_at_ms >= 0 && next_tick_at_ms >= 0
				&& (expires_at_ms == 0 || expires_at_ms >= applied_at_ms)
				&& (next_tick_at_ms == 0 || (next_tick_at_ms >= applied_at_ms
					&& (expires_at_ms == 0 || next_tick_at_ms <= expires_at_ms)));
		}

		inline bool validate_event(const RuntimeEvent& event)
		{
			if (event.sequence == 0 || event.occurred_at_ms < 0
				|| event.type < RuntimeEventType::Cast
				|| event.type > RuntimeEventType::Teleport
				|| !amounts_are_canonical(event)) return false;
			switch (event.type)
			{
			case RuntimeEventType::Cast:
			{
				const bool rejected = event.cast_phase == SkillCastPhase::Rejected;
				return cast_phase_and_reason_match(event.cast_phase, event.failure_reason)
					&& event.request_id.isValid() && event.skill_id.isValid()
					&& is_zero_entity_ref(event.target_entity_id, event.target_entity_kind)
					&& is_optional_entity_ref(event.source_entity_id, event.source_entity_kind)
					&& target_is_valid(event.target)
					&& combat_unused_enums_are_zero(event) && !event.flag
					&& status_fields_are_zero(event) && amounts_are_zero(event)
					&& (rejected
						? !event.cast_id.isValid() && event.skill_level == 0
						: event.cast_id.isValid() && event.skill_level != 0
							&& is_valid_entity_ref(
								event.source_entity_id, event.source_entity_kind));
			}
			case RuntimeEventType::Damage:
				return common_unused_enums_are_zero(event)
					&& is_valid_damage_type(event.damage_type)
					&& is_valid_hit_outcome(event.hit_outcome)
					&& event.resource_type == ResourceType::Health
					&& event.status_removal_reason == StatusRemovalReason::Expired
					&& ids_for_skill_effect_are_valid(event) && target_is_zero(event.target)
					&& status_fields_are_zero(event)
					&& event.attempted_amount >= 0 && event.mitigated_amount >= 0
					&& event.absorbed_amount >= 0 && event.blocked_amount >= 0
					&& event.effective_amount >= 0 && event.value_after >= 0
					&& event.effective_amount <= event.attempted_amount
					&& is_zero_number(event.overheal_amount);
			case RuntimeEventType::Healing:
				return common_unused_enums_are_zero(event) && combat_unused_enums_are_zero(event)
					&& ids_for_skill_effect_are_valid(event) && target_is_zero(event.target)
					&& status_fields_are_zero(event)
					&& event.attempted_amount >= 0 && event.effective_amount >= 0
					&& event.overheal_amount >= 0 && event.value_after >= 0
					&& event.effective_amount <= event.attempted_amount
					&& event.overheal_amount <= event.attempted_amount
					&& is_zero_number(event.mitigated_amount)
					&& is_zero_number(event.absorbed_amount)
					&& is_zero_number(event.blocked_amount);
			case RuntimeEventType::ResourceChanged:
				return common_unused_enums_are_zero(event)
					&& event.damage_type == DamageType::Physical
					&& event.hit_outcome == HitOutcome::Uninitialized
					&& is_valid_resource_type(event.resource_type)
					&& event.status_removal_reason == StatusRemovalReason::Expired
					&& !event.flag && ids_for_skill_effect_are_valid(event)
					&& target_is_zero(event.target) && status_fields_are_zero(event)
					&& is_zero_number(event.attempted_amount)
					&& is_zero_number(event.mitigated_amount)
					&& is_zero_number(event.absorbed_amount)
					&& is_zero_number(event.blocked_amount)
					&& is_zero_number(event.overheal_amount)
					&& event.value_after >= 0;
			case RuntimeEventType::StatusApplied:
				return common_unused_enums_are_zero(event) && combat_unused_enums_are_zero(event)
					&& !event.flag && ids_for_skill_effect_are_valid(event)
					&& target_is_zero(event.target) && amounts_are_zero(event)
					&& event.status_instance_id.isValid() && event.status_effect_id.isValid()
					&& event.status_stack_count != 0 && event.status_level != 0
					&& status_times_are_valid(event.occurred_at_ms,
						event.status_expires_at_ms, event.status_next_tick_at_ms);
			case RuntimeEventType::StatusRemoved:
				return common_unused_enums_are_zero(event)
					&& event.damage_type == DamageType::Physical
					&& event.hit_outcome == HitOutcome::Uninitialized
					&& event.resource_type == ResourceType::Health
					&& is_valid_removal_reason(event.status_removal_reason) && !event.flag
					&& is_zero_entity_ref(event.source_entity_id, event.source_entity_kind)
					&& is_valid_entity_ref(event.target_entity_id, event.target_entity_kind)
					&& !event.cast_id.isValid() && !event.request_id.isValid()
					&& !event.skill_id.isValid() && event.skill_level == 0
					&& target_is_zero(event.target) && amounts_are_zero(event)
					&& event.status_instance_id.isValid() && event.status_effect_id.isValid()
					&& event.status_stack_count == 0 && event.status_level == 0
					&& event.status_expires_at_ms == 0 && event.status_next_tick_at_ms == 0;
			case RuntimeEventType::Teleport:
				return common_unused_enums_are_zero(event) && combat_unused_enums_are_zero(event)
					&& !event.flag
					&& is_valid_entity_ref(event.source_entity_id, event.source_entity_kind)
					&& is_zero_entity_ref(event.target_entity_id, event.target_entity_kind)
					&& event.cast_id.isValid() && !event.request_id.isValid()
					&& event.skill_id.isValid() && event.skill_level != 0
					&& target_is_valid(event.target)
					&& event.target.kind == TargetKind::GroundPoint
					&& status_fields_are_zero(event) && amounts_are_zero(event);
			case RuntimeEventType::CooldownChanged:
				return false;
			}
			return false;
		}

		inline void append_event(std::vector<std::uint8_t>& output, const RuntimeEvent& event)
		{
			append_u64(output, event.sequence);
			output.push_back(static_cast<std::uint8_t>(event.type));
			output.push_back(static_cast<std::uint8_t>(event.cast_phase));
			output.push_back(static_cast<std::uint8_t>(event.failure_reason));
			output.push_back(static_cast<std::uint8_t>(event.damage_type));
			output.push_back(static_cast<std::uint8_t>(event.hit_outcome));
			output.push_back(static_cast<std::uint8_t>(event.resource_type));
			output.push_back(static_cast<std::uint8_t>(event.status_removal_reason));
			output.push_back(event.flag ? 1 : 0);
			output.push_back(static_cast<std::uint8_t>(event.source_entity_kind));
			output.push_back(static_cast<std::uint8_t>(event.target_entity_kind));
			append_u16(output, 0);
			append_u64(output, static_cast<std::uint64_t>(event.occurred_at_ms));
			append_u64(output, event.source_entity_id.value);
			append_u64(output, event.target_entity_id.value);
			append_u64(output, event.cast_id.value);
			append_u64(output, event.request_id.value);
			append_u32(output, event.skill_id.value);
			append_u16(output, event.skill_level);
			append_u16(output, 0);
			append_target(output, event.target);
			append_u64(output, event.status_instance_id.value);
			append_u32(output, event.status_effect_id.value);
			append_u16(output, event.status_stack_count);
			append_u16(output, event.status_level);
			append_u64(output, static_cast<std::uint64_t>(event.status_expires_at_ms));
			append_u64(output, static_cast<std::uint64_t>(event.status_next_tick_at_ms));
			append_f64(output, event.attempted_amount);
			append_f64(output, event.mitigated_amount);
			append_f64(output, event.absorbed_amount);
			append_f64(output, event.blocked_amount);
			append_f64(output, event.effective_amount);
			append_f64(output, event.overheal_amount);
			append_f64(output, event.value_after);
		}

		inline bool read_event_fields(std::span<const std::uint8_t> input,
			std::size_t& offset, RuntimeEvent& event)
		{
			const std::size_t start = offset;
			std::uint64_t occurred_at = 0;
			std::uint64_t source_id = 0;
			std::uint64_t target_id = 0;
			std::uint64_t cast_id = 0;
			std::uint64_t request_id = 0;
			std::uint32_t skill_id = 0;
			std::uint16_t reserved = 0;
			std::uint64_t status_instance_id = 0;
			std::uint32_t status_effect_id = 0;
			std::uint64_t expires_at = 0;
			std::uint64_t next_tick_at = 0;
			event = {};
			if (!read_u64(input, offset, event.sequence) || offset + 10 > input.size())
				return false;
			event.type = static_cast<RuntimeEventType>(input[offset++]);
			event.cast_phase = static_cast<SkillCastPhase>(input[offset++]);
			event.failure_reason = static_cast<SkillCastFailureReason>(input[offset++]);
			event.damage_type = static_cast<DamageType>(input[offset++]);
			event.hit_outcome = static_cast<HitOutcome>(input[offset++]);
			event.resource_type = static_cast<ResourceType>(input[offset++]);
			event.status_removal_reason = static_cast<StatusRemovalReason>(input[offset++]);
			const std::uint8_t flag = input[offset++];
			event.source_entity_kind = static_cast<EntityKind>(input[offset++]);
			event.target_entity_kind = static_cast<EntityKind>(input[offset++]);
			if (flag > 1 || !read_u16(input, offset, reserved) || reserved != 0
				|| !read_u64(input, offset, occurred_at)
				|| !read_u64(input, offset, source_id)
				|| !read_u64(input, offset, target_id)
				|| !read_u64(input, offset, cast_id)
				|| !read_u64(input, offset, request_id)
				|| !read_u32(input, offset, skill_id)
				|| !read_u16(input, offset, event.skill_level)
				|| !read_u16(input, offset, reserved) || reserved != 0
				|| !read_target(input, offset, event.target)
				|| !read_u64(input, offset, status_instance_id)
				|| !read_u32(input, offset, status_effect_id)
				|| !read_u16(input, offset, event.status_stack_count)
				|| !read_u16(input, offset, event.status_level)
				|| !read_u64(input, offset, expires_at)
				|| !read_u64(input, offset, next_tick_at)
				|| !read_f64(input, offset, event.attempted_amount)
				|| !read_f64(input, offset, event.mitigated_amount)
				|| !read_f64(input, offset, event.absorbed_amount)
				|| !read_f64(input, offset, event.blocked_amount)
				|| !read_f64(input, offset, event.effective_amount)
				|| !read_f64(input, offset, event.overheal_amount)
				|| !read_f64(input, offset, event.value_after)) return false;
			event.flag = flag != 0;
			event.occurred_at_ms = static_cast<TimestampMs>(occurred_at);
			event.source_entity_id = EntityId{source_id};
			event.target_entity_id = EntityId{target_id};
			event.cast_id = CastId{cast_id};
			event.request_id = RequestId{request_id};
			event.skill_id = SkillId{skill_id};
			event.status_instance_id = EffectInstanceId{status_instance_id};
			event.status_effect_id = StatusEffectId{status_effect_id};
			event.status_expires_at_ms = static_cast<TimestampMs>(expires_at);
			event.status_next_tick_at_ms = static_cast<TimestampMs>(next_tick_at);
			return offset - start == RuntimeEventEntryBytes;
		}

		inline bool read_event(std::span<const std::uint8_t> input,
			std::size_t& offset, RuntimeEvent& event)
		{
			return read_event_fields(input, offset, event) && validate_event(event);
		}

		inline bool statuses_are_canonical(
			const std::vector<StatusSnapshotEntry>& statuses,
			const TimestampMs server_timestamp_ms)
		{
			if (statuses.size() > MaximumSnapshotStatuses) return false;
			std::uint64_t previous = 0;
			for (const StatusSnapshotEntry& status : statuses)
			{
				if (!status.status_instance_id.isValid()
					|| status.status_instance_id.value <= previous
					|| !status.status_effect_id.isValid()
					|| !is_valid_entity_ref(status.source_entity_id, status.source_entity_kind)
					|| !is_valid_entity_ref(status.target_entity_id, status.target_entity_kind)
					|| status.status_level == 0 || status.stack_count == 0
					|| !status_times_are_valid(
						status.applied_at_ms, status.expires_at_ms, status.next_tick_at_ms)
					|| status.applied_at_ms > server_timestamp_ms) return false;
				previous = status.status_instance_id.value;
			}
			return true;
		}

		inline void append_status(std::vector<std::uint8_t>& output,
			const StatusSnapshotEntry& status)
		{
			append_u64(output, status.status_instance_id.value);
			append_u32(output, status.status_effect_id.value);
			output.push_back(static_cast<std::uint8_t>(status.source_entity_kind));
			output.push_back(static_cast<std::uint8_t>(status.target_entity_kind));
			append_u16(output, status.status_level);
			append_u64(output, status.source_entity_id.value);
			append_u64(output, status.target_entity_id.value);
			append_u16(output, status.stack_count);
			append_u16(output, 0);
			append_u64(output, static_cast<std::uint64_t>(status.applied_at_ms));
			append_u64(output, static_cast<std::uint64_t>(status.expires_at_ms));
			append_u64(output, static_cast<std::uint64_t>(status.next_tick_at_ms));
			append_u32(output, 0);
		}

		inline bool read_status(std::span<const std::uint8_t> input,
			std::size_t& offset, StatusSnapshotEntry& status)
		{
			const std::size_t start = offset;
			std::uint64_t instance_id = 0;
			std::uint32_t effect_id = 0;
			std::uint64_t source_id = 0;
			std::uint64_t target_id = 0;
			std::uint16_t reserved16 = 0;
			std::uint32_t reserved32 = 0;
			std::uint64_t applied_at = 0;
			std::uint64_t expires_at = 0;
			std::uint64_t next_tick_at = 0;
			status = {};
			if (!read_u64(input, offset, instance_id)
				|| !read_u32(input, offset, effect_id) || offset + 2 > input.size())
				return false;
			status.source_entity_kind = static_cast<EntityKind>(input[offset++]);
			status.target_entity_kind = static_cast<EntityKind>(input[offset++]);
			if (!read_u16(input, offset, status.status_level)
				|| !read_u64(input, offset, source_id)
				|| !read_u64(input, offset, target_id)
				|| !read_u16(input, offset, status.stack_count)
				|| !read_u16(input, offset, reserved16) || reserved16 != 0
				|| !read_u64(input, offset, applied_at)
				|| !read_u64(input, offset, expires_at)
				|| !read_u64(input, offset, next_tick_at)
				|| !read_u32(input, offset, reserved32) || reserved32 != 0) return false;
			status.status_instance_id = EffectInstanceId{instance_id};
			status.status_effect_id = StatusEffectId{effect_id};
			status.source_entity_id = EntityId{source_id};
			status.target_entity_id = EntityId{target_id};
			status.applied_at_ms = static_cast<TimestampMs>(applied_at);
			status.expires_at_ms = static_cast<TimestampMs>(expires_at);
			status.next_tick_at_ms = static_cast<TimestampMs>(next_tick_at);
			return offset - start == StatusSnapshotEntryBytes;
		}
	}

	[[nodiscard]] inline bool IsValidRuntimeEvent(const RuntimeEvent& event)
	{
		return detail::validate_event(event);
	}

	inline bool EncodeRuntimeEventBatch(const RuntimeEventBatch& batch,
		std::vector<std::uint8_t>& output)
	{
		if (batch.events.empty() || batch.events.size() > MaximumBatchEvents
			|| batch.server_timestamp_ms < 0
			|| batch.first_sequence != batch.events.front().sequence
			|| batch.latest_sequence != batch.events.back().sequence) return false;
		std::uint64_t previous = 0;
		for (std::size_t index = 0; index < batch.events.size(); ++index)
		{
			const RuntimeEvent& event = batch.events[index];
			if (!detail::validate_event(event)
				|| event.occurred_at_ms > batch.server_timestamp_ms
				|| (index != 0 && (previous == std::numeric_limits<std::uint64_t>::max()
					|| event.sequence != previous + 1))) return false;
			previous = event.sequence;
		}
		const std::size_t payload_size = RuntimeEventBatchHeaderBytes
			+ batch.events.size() * RuntimeEventEntryBytes;
		if (payload_size > MaximumPayloadBytes
			|| payload_size > std::numeric_limits<std::uint16_t>::max()) return false;
		output.clear();
		output.reserve(payload_size);
		detail::append_u16(output, SchemaVersion);
		detail::append_u16(output, static_cast<std::uint16_t>(batch.events.size()));
		detail::append_u32(output, 0);
		detail::append_u64(output, batch.first_sequence);
		detail::append_u64(output, batch.latest_sequence);
		detail::append_u64(output, static_cast<std::uint64_t>(batch.server_timestamp_ms));
		for (const RuntimeEvent& event : batch.events) detail::append_event(output, event);
		return output.size() == payload_size;
	}

	inline bool DecodeRuntimeEventBatch(std::span<const std::uint8_t> input,
		RuntimeEventBatch& batch)
	{
		if (input.size() < RuntimeEventBatchHeaderBytes
			|| input.size() > MaximumPayloadBytes
			|| input.size() > std::numeric_limits<std::uint16_t>::max()) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		std::uint16_t count = 0;
		std::uint32_t reserved = 0;
		std::uint64_t server_timestamp = 0;
		batch = {};
		if (!detail::read_u16(input, offset, schema) || schema != SchemaVersion
			|| !detail::read_u16(input, offset, count)
			|| count == 0 || count > MaximumBatchEvents
			|| !detail::read_u32(input, offset, reserved) || reserved != 0
			|| !detail::read_u64(input, offset, batch.first_sequence)
			|| !detail::read_u64(input, offset, batch.latest_sequence)
			|| !detail::read_u64(input, offset, server_timestamp)
			|| input.size() != RuntimeEventBatchHeaderBytes
				+ static_cast<std::size_t>(count) * RuntimeEventEntryBytes) return false;
		batch.server_timestamp_ms = static_cast<TimestampMs>(server_timestamp);
		batch.events.reserve(count);
		for (std::uint16_t index = 0; index < count; ++index)
		{
			RuntimeEvent event;
			if (!detail::read_event(input, offset, event)) return false;
			batch.events.push_back(event);
		}
		std::vector<std::uint8_t> canonical;
		return offset == input.size() && EncodeRuntimeEventBatch(batch, canonical)
			&& std::equal(canonical.begin(), canonical.end(), input.begin(), input.end());
	}

	inline bool EncodeRecoveryRequest(const RecoveryRequest& request,
		std::vector<std::uint8_t>& output)
	{
		if (!request.request_id.isValid()) return false;
		output.clear();
		output.reserve(RecoveryRequestBytes);
		detail::append_u16(output, SchemaVersion);
		detail::append_u16(output, 0);
		detail::append_u64(output, request.request_id.value);
		detail::append_u64(output, request.last_applied_sequence);
		return output.size() == RecoveryRequestBytes;
	}

	inline bool DecodeRecoveryRequest(std::span<const std::uint8_t> input,
		RecoveryRequest& request)
	{
		if (input.size() != RecoveryRequestBytes) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		std::uint16_t reserved = 0;
		request = {};
		return detail::read_u16(input, offset, schema) && schema == SchemaVersion
			&& detail::read_u16(input, offset, reserved) && reserved == 0
			&& detail::read_u64(input, offset, request.request_id.value)
			&& detail::read_u64(input, offset, request.last_applied_sequence)
			&& offset == input.size() && request.request_id.isValid();
	}

	inline bool EncodeRecoverySnapshot(const RecoverySnapshot& snapshot,
		std::vector<std::uint8_t>& output)
	{
		if (!snapshot.request_id.isValid()
			|| snapshot.code < RecoveryResultCode::Success
			|| snapshot.code > RecoveryResultCode::SequenceAhead) return false;
		const bool success = snapshot.code == RecoveryResultCode::Success;
		if (success)
		{
			if (snapshot.server_timestamp_ms < 0 || snapshot.remaining_skill_energy < 0
				|| (snapshot.latest_sequence == 0
					? snapshot.baseline_sequence != 0
					: snapshot.baseline_sequence == 0
						|| snapshot.baseline_sequence > snapshot.latest_sequence)
				|| !detail::statuses_are_canonical(
					snapshot.statuses, snapshot.server_timestamp_ms)) return false;
		}
		else if (snapshot.baseline_sequence != 0 || snapshot.latest_sequence != 0
			|| snapshot.server_timestamp_ms != 0 || snapshot.remaining_skill_energy != 0
			|| !snapshot.statuses.empty()) return false;
		const std::size_t payload_size = RecoverySnapshotHeaderBytes
			+ snapshot.statuses.size() * StatusSnapshotEntryBytes;
		if (payload_size > MaximumRecoverySnapshotPayloadBytes
			|| payload_size > std::numeric_limits<std::uint16_t>::max()) return false;
		output.clear();
		output.reserve(payload_size);
		detail::append_u16(output, SchemaVersion);
		output.push_back(static_cast<std::uint8_t>(snapshot.code));
		output.push_back(0);
		detail::append_u64(output, snapshot.request_id.value);
		detail::append_u64(output, snapshot.baseline_sequence);
		detail::append_u64(output, snapshot.latest_sequence);
		detail::append_u64(output, static_cast<std::uint64_t>(snapshot.server_timestamp_ms));
		detail::append_u32(output, static_cast<std::uint32_t>(snapshot.remaining_skill_energy));
		detail::append_u16(output, static_cast<std::uint16_t>(snapshot.statuses.size()));
		detail::append_u16(output, 0);
		for (const StatusSnapshotEntry& status : snapshot.statuses)
			detail::append_status(output, status);
		return output.size() == payload_size;
	}

	inline bool DecodeRecoverySnapshot(std::span<const std::uint8_t> input,
		RecoverySnapshot& snapshot)
	{
		if (input.size() < RecoverySnapshotHeaderBytes
			|| input.size() > MaximumRecoverySnapshotPayloadBytes
			|| input.size() > std::numeric_limits<std::uint16_t>::max()) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		std::uint64_t server_timestamp = 0;
		std::uint32_t energy = 0;
		std::uint16_t count = 0;
		std::uint16_t reserved = 0;
		snapshot = {};
		if (!detail::read_u16(input, offset, schema) || schema != SchemaVersion
			|| offset + 2 > input.size()) return false;
		snapshot.code = static_cast<RecoveryResultCode>(input[offset++]);
		if (input[offset++] != 0
			|| !detail::read_u64(input, offset, snapshot.request_id.value)
			|| !detail::read_u64(input, offset, snapshot.baseline_sequence)
			|| !detail::read_u64(input, offset, snapshot.latest_sequence)
			|| !detail::read_u64(input, offset, server_timestamp)
			|| !detail::read_u32(input, offset, energy)
			|| !detail::read_u16(input, offset, count)
			|| !detail::read_u16(input, offset, reserved) || reserved != 0
			|| count > MaximumSnapshotStatuses
			|| input.size() != RecoverySnapshotHeaderBytes
				+ static_cast<std::size_t>(count) * StatusSnapshotEntryBytes) return false;
		snapshot.server_timestamp_ms = static_cast<TimestampMs>(server_timestamp);
		snapshot.remaining_skill_energy = static_cast<std::int32_t>(energy);
		snapshot.statuses.reserve(count);
		for (std::uint16_t index = 0; index < count; ++index)
		{
			StatusSnapshotEntry status;
			if (!detail::read_status(input, offset, status)) return false;
			snapshot.statuses.push_back(status);
		}
		std::vector<std::uint8_t> canonical;
		return offset == input.size() && EncodeRecoverySnapshot(snapshot, canonical)
			&& std::equal(canonical.begin(), canonical.end(), input.begin(), input.end());
	}
}
