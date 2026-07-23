#pragma once

#include "SkillTypes.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace mmo::skill_wire
{
	inline constexpr std::uint16_t SchemaVersion = 1;
	inline constexpr std::uint16_t CommandSkillCast = 3010;
	inline constexpr std::uint16_t CommandSkillBook = 3011;
	inline constexpr std::uint16_t CommandSkillBookMutation = 3012;
	inline constexpr std::size_t CastRequestBytes = 48;
	inline constexpr std::size_t CastResultBytes = 78;
	inline constexpr std::size_t SkillBookRequestBytes = 18;
	inline constexpr std::size_t SkillBookMutationRequestBytes = 36;
	inline constexpr std::size_t SkillBookMutationResultBytes = 54;
	inline constexpr std::size_t SkillBookResultHeaderBytes = 76;
	inline constexpr std::size_t LearnedSkillEntryBytes = 14;
	inline constexpr std::size_t SkillCooldownEntryBytes = 28;
	inline constexpr std::size_t MaximumSkillBookEntries = 64;
	inline constexpr double DirectionScale = 1'000'000.0;

	enum class SkillBookResultCode : std::uint8_t
	{
		Success = 0,
		InvalidRequest = 1,
		VersionMismatch = 2,
		SessionUnavailable = 3,
		CatalogMismatch = 4,
		CatalogUnavailable = 5,
		ServerBusy = 6
	};

	enum class SkillBookMutationOperation : std::uint8_t
	{
		Learn = 1,
		Upgrade = 2
	};

	enum class SkillBookMutationResultCode : std::uint8_t
	{
		Success = 0,
		InvalidRequest = 1,
		VersionMismatch = 2,
		SessionUnavailable = 3,
		CatalogMismatch = 4,
		CatalogUnavailable = 5,
		ServerBusy = 6,
		RevisionConflict = 7,
		UnknownSkill = 8,
		AlreadyLearned = 9,
		NotLearned = 10,
		LevelMismatch = 11,
		DataNotConfirmed = 12,
		MaximumLevelReached = 13,
		PrerequisiteNotMet = 14,
		InsufficientCost = 15,
		PersistenceFailed = 16
	};

	[[nodiscard]] constexpr bool RequiresAuthoritativeSkillBookResync(
		const SkillBookMutationResultCode code) noexcept
	{
		return code == SkillBookMutationResultCode::Success
			|| code == SkillBookMutationResultCode::RevisionConflict
			|| code == SkillBookMutationResultCode::AlreadyLearned
			|| code == SkillBookMutationResultCode::NotLearned
			|| code == SkillBookMutationResultCode::LevelMismatch
			|| code == SkillBookMutationResultCode::PersistenceFailed;
	}

	struct SkillBookMutationWireRequest
	{
		std::uint16_t schema_version{SchemaVersion};
		SkillBookMutationOperation operation{SkillBookMutationOperation::Learn};
		RequestId request_id{};
		std::uint64_t catalog_fingerprint{};
		std::uint64_t expected_skill_book_revision{};
		SkillId skill_id{};
		std::uint16_t expected_current_level{};
	};

	struct SkillBookMutationWireResult
	{
		std::uint16_t schema_version{SchemaVersion};
		SkillBookMutationResultCode code{
			SkillBookMutationResultCode::InvalidRequest};
		SkillBookMutationOperation operation{SkillBookMutationOperation::Learn};
		RequestId request_id{};
		std::uint64_t catalog_fingerprint{};
		std::uint64_t authoritative_skill_book_revision{};
		SkillId skill_id{};
		std::uint16_t result_level{};
		TimestampMs learned_at_ms{};
		TimestampMs server_timestamp_ms{};

		[[nodiscard]] bool succeeded() const noexcept
		{
			return code == SkillBookMutationResultCode::Success;
		}
		bool synthetic_failure{};
	};

	struct SkillCastWireResult
	{
		std::uint16_t schema_version{SchemaVersion};
		RequestId request_id{};
		CastId cast_id{};
		EntityId caster_entity_id{};
		SkillId skill_id{};
		std::uint16_t skill_level{1};
		SkillCastPhase phase{SkillCastPhase::Rejected};
		SkillCastFailureReason failure_reason{SkillCastFailureReason::Uninitialized};
		TimestampMs started_at_ms{};
		TimestampMs completes_at_ms{};
		TimestampMs server_timestamp_ms{};
		TimestampMs skill_ready_at_ms{};
		TimestampMs global_ready_at_ms{};
		std::int32_t remaining_skill_energy{};

		// Client-local request context. This is populated after response correlation
		// and is deliberately not serialized in the 78-byte server result.
		TargetSpec original_target{};
		bool synthetic_failure{};
	};

	struct SkillBookWireResult
	{
		std::uint16_t schema_version{SchemaVersion};
		SkillBookResultCode code{SkillBookResultCode::InvalidRequest};
		RequestId request_id{};
		std::uint64_t catalog_fingerprint{};
		CharacterId character_id{};
		EntityId caster_entity_id{};
		std::uint64_t skill_book_revision{};
		std::uint64_t cooldown_revision{};
		TimestampMs server_timestamp_ms{};
		TimestampMs global_ready_at_ms{};
		std::int32_t remaining_skill_energy{};
		std::vector<LearnedSkillState> learned_skills{};
		std::vector<SkillCooldownState> cooldowns{};

		bool succeeded() const { return code == SkillBookResultCode::Success; }
		bool synthetic_failure{};
	};

	namespace detail
	{
		inline void append_u16(std::vector<std::uint8_t>& output, std::uint16_t value)
		{
			output.push_back(static_cast<std::uint8_t>(value & 0xffu));
			output.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
		}

		inline void append_u32(std::vector<std::uint8_t>& output, std::uint32_t value)
		{
			for (std::uint32_t shift = 0; shift < 32; shift += 8)
			{
				output.push_back(static_cast<std::uint8_t>((value >> shift) & 0xffu));
			}
		}

		inline void append_u64(std::vector<std::uint8_t>& output, std::uint64_t value)
		{
			for (std::uint32_t shift = 0; shift < 64; shift += 8)
			{
				output.push_back(static_cast<std::uint8_t>((value >> shift) & 0xffu));
			}
		}

		inline bool read_u16(std::span<const std::uint8_t> input, std::size_t& offset, std::uint16_t& value)
		{
			if (offset + 2 > input.size()) return false;
			value = static_cast<std::uint16_t>(input[offset])
				| (static_cast<std::uint16_t>(input[offset + 1]) << 8u);
			offset += 2;
			return true;
		}

		inline bool read_u32(std::span<const std::uint8_t> input, std::size_t& offset, std::uint32_t& value)
		{
			if (offset + 4 > input.size()) return false;
			value = 0;
			for (std::uint32_t shift = 0; shift < 32; shift += 8)
			{
				value |= static_cast<std::uint32_t>(input[offset++]) << shift;
			}
			return true;
		}

		inline bool read_u64(std::span<const std::uint8_t> input, std::size_t& offset, std::uint64_t& value)
		{
			if (offset + 8 > input.size()) return false;
			value = 0;
			for (std::uint32_t shift = 0; shift < 64; shift += 8)
			{
				value |= static_cast<std::uint64_t>(input[offset++]) << shift;
			}
			return true;
		}

		inline bool to_i32(double value, double scale, std::int32_t& output)
		{
			if (!std::isfinite(value)) return false;
			const double scaled = std::round(value * scale);
			if (scaled < static_cast<double>(std::numeric_limits<std::int32_t>::min())
				|| scaled > static_cast<double>(std::numeric_limits<std::int32_t>::max())) return false;
			output = static_cast<std::int32_t>(scaled);
			return true;
		}
	}

	inline bool EncodeSkillCastRequest(
		RequestId request_id,
		const SkillCastCommand& command,
		std::vector<std::uint8_t>& output)
	{
		if (!request_id.isValid() || !command.skill_id.isValid()
			|| static_cast<std::uint8_t>(command.target.kind)
				> static_cast<std::uint8_t>(TargetKind::Direction)) return false;
		if (command.target.kind == TargetKind::Entity
			&& (!command.target.entity.id.isValid()
				|| command.target.entity.kind == EntityKind::Unknown)) return false;

		std::int32_t values[6]{};
		if (!detail::to_i32(command.target.position_centimeters.x, 1.0, values[0])
			|| !detail::to_i32(command.target.position_centimeters.y, 1.0, values[1])
			|| !detail::to_i32(command.target.position_centimeters.z, 1.0, values[2])
			|| !detail::to_i32(command.target.direction.x, DirectionScale, values[3])
			|| !detail::to_i32(command.target.direction.y, DirectionScale, values[4])
			|| !detail::to_i32(command.target.direction.z, DirectionScale, values[5])) return false;
		if (command.target.kind == TargetKind::Direction
			&& values[3] == 0 && values[4] == 0 && values[5] == 0) return false;

		output.clear();
		output.reserve(CastRequestBytes);
		detail::append_u16(output, SchemaVersion);
		detail::append_u64(output, request_id.value);
		detail::append_u32(output, command.skill_id.value);
		output.push_back(static_cast<std::uint8_t>(command.target.kind));
		output.push_back(static_cast<std::uint8_t>(command.target.entity.kind));
		detail::append_u64(output, command.target.entity.id.value);
		for (const std::int32_t value : values)
		{
			detail::append_u32(output, static_cast<std::uint32_t>(value));
		}
		return output.size() == CastRequestBytes;
	}

	inline bool DecodeSkillCastRequest(
		std::span<const std::uint8_t> input,
		RequestId& request_id,
		SkillCastCommand& command)
	{
		if (input.size() != CastRequestBytes) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		std::uint32_t skill_id = 0;
		std::uint64_t entity_id = 0;
		if (!detail::read_u16(input, offset, schema) || schema != SchemaVersion
			|| !detail::read_u64(input, offset, request_id.value)
			|| !detail::read_u32(input, offset, skill_id)) return false;
		const std::uint8_t target_kind = input[offset++];
		const std::uint8_t entity_kind = input[offset++];
		if (!detail::read_u64(input, offset, entity_id)) return false;
		if (!request_id.isValid() || skill_id == 0
			|| target_kind > static_cast<std::uint8_t>(TargetKind::Direction)
			|| entity_kind > static_cast<std::uint8_t>(EntityKind::Projectile)) return false;

		std::uint32_t raw_values[6]{};
		for (std::uint32_t& value : raw_values)
		{
			if (!detail::read_u32(input, offset, value)) return false;
		}
		command = SkillCastCommand{};
		command.skill_id = SkillId{skill_id};
		command.target.kind = static_cast<TargetKind>(target_kind);
		command.target.entity.id = EntityId{entity_id};
		command.target.entity.kind = static_cast<EntityKind>(entity_kind);
		command.target.position_centimeters = {
			static_cast<double>(static_cast<std::int32_t>(raw_values[0])),
			static_cast<double>(static_cast<std::int32_t>(raw_values[1])),
			static_cast<double>(static_cast<std::int32_t>(raw_values[2]))};
		command.target.direction = {
			static_cast<double>(static_cast<std::int32_t>(raw_values[3])) / DirectionScale,
			static_cast<double>(static_cast<std::int32_t>(raw_values[4])) / DirectionScale,
			static_cast<double>(static_cast<std::int32_t>(raw_values[5])) / DirectionScale};
		return offset == input.size()
			&& (command.target.kind != TargetKind::Entity
				|| (command.target.entity.id.isValid()
					&& command.target.entity.kind != EntityKind::Unknown))
			&& (command.target.kind != TargetKind::Direction
				|| command.target.direction.x != 0.0
				|| command.target.direction.y != 0.0
				|| command.target.direction.z != 0.0);
	}

	inline bool DecodeSkillCastResult(
		std::span<const std::uint8_t> input,
		SkillCastWireResult& result)
	{
		if (input.size() != CastResultBytes) return false;
		result.original_target = {};
		result.synthetic_failure = false;
		std::size_t offset = 0;
		std::uint64_t caster_id = 0;
		std::uint32_t skill_id = 0;
		std::uint32_t remaining = 0;
		if (!detail::read_u16(input, offset, result.schema_version)
			|| result.schema_version != SchemaVersion
			|| !detail::read_u64(input, offset, result.request_id.value)
			|| !detail::read_u64(input, offset, result.cast_id.value)
			|| !detail::read_u64(input, offset, caster_id)
			|| !detail::read_u32(input, offset, skill_id)
			|| !detail::read_u16(input, offset, result.skill_level)) return false;
		const std::uint8_t phase = input[offset++];
		const std::uint8_t failure = input[offset++];
		std::uint64_t timestamps[5]{};
		for (std::uint64_t& timestamp : timestamps)
		{
			if (!detail::read_u64(input, offset, timestamp)) return false;
		}
		if (!detail::read_u32(input, offset, remaining)) return false;
		if (!result.request_id.isValid() || skill_id == 0
			|| phase < static_cast<std::uint8_t>(SkillCastPhase::Requested)
			|| phase > static_cast<std::uint8_t>(SkillCastPhase::Rejected)
			|| failure < static_cast<std::uint8_t>(SkillCastFailureReason::None)
			|| failure > static_cast<std::uint8_t>(SkillCastFailureReason::DataNotConfirmed)) return false;
		result.caster_entity_id = EntityId{caster_id};
		result.skill_id = SkillId{skill_id};
		result.phase = static_cast<SkillCastPhase>(phase);
		result.failure_reason = static_cast<SkillCastFailureReason>(failure);
		result.started_at_ms = static_cast<TimestampMs>(timestamps[0]);
		result.completes_at_ms = static_cast<TimestampMs>(timestamps[1]);
		result.server_timestamp_ms = static_cast<TimestampMs>(timestamps[2]);
		result.skill_ready_at_ms = static_cast<TimestampMs>(timestamps[3]);
		result.global_ready_at_ms = static_cast<TimestampMs>(timestamps[4]);
		result.remaining_skill_energy = static_cast<std::int32_t>(remaining);
		const bool has_cast = result.phase != SkillCastPhase::Rejected;
		const bool rejection_failure = result.failure_reason >= SkillCastFailureReason::UnknownSkill
			&& result.failure_reason != SkillCastFailureReason::Interrupted
			&& result.failure_reason != SkillCastFailureReason::Cancelled;
		const bool phase_and_failure_match = result.phase == SkillCastPhase::Interrupted
			? result.failure_reason == SkillCastFailureReason::Interrupted
			: result.phase == SkillCastPhase::Cancelled
				? result.failure_reason == SkillCastFailureReason::Cancelled
				: has_cast
					? result.failure_reason == SkillCastFailureReason::None
					: rejection_failure;
		return offset == input.size() && phase_and_failure_match
			&& (has_cast
				? result.cast_id.isValid() && result.caster_entity_id.isValid()
					&& result.skill_level > 0
					&& result.completes_at_ms >= result.started_at_ms
					&& result.server_timestamp_ms >= result.started_at_ms
				: !result.cast_id.isValid())
			&& result.started_at_ms >= 0 && result.completes_at_ms >= 0
			&& result.server_timestamp_ms >= 0 && result.skill_ready_at_ms >= 0
			&& result.global_ready_at_ms >= 0 && result.remaining_skill_energy >= 0;
	}

	inline bool EncodeSkillCastResult(
		const SkillCastWireResult& result,
		std::vector<std::uint8_t>& output)
	{
		if (result.schema_version != SchemaVersion || !result.request_id.isValid()
			|| !result.skill_id.isValid()
			|| static_cast<std::uint8_t>(result.phase)
				< static_cast<std::uint8_t>(SkillCastPhase::Requested)
			|| static_cast<std::uint8_t>(result.phase)
				> static_cast<std::uint8_t>(SkillCastPhase::Rejected)
			|| static_cast<std::uint8_t>(result.failure_reason)
				< static_cast<std::uint8_t>(SkillCastFailureReason::None)
			|| static_cast<std::uint8_t>(result.failure_reason)
				> static_cast<std::uint8_t>(SkillCastFailureReason::DataNotConfirmed)
			|| result.started_at_ms < 0 || result.completes_at_ms < 0
			|| result.server_timestamp_ms < 0 || result.skill_ready_at_ms < 0
			|| result.global_ready_at_ms < 0 || result.remaining_skill_energy < 0)
		{
			return false;
		}
		const bool has_cast = result.phase != SkillCastPhase::Rejected;
		const bool rejection_failure = result.failure_reason >= SkillCastFailureReason::UnknownSkill
			&& result.failure_reason != SkillCastFailureReason::Interrupted
			&& result.failure_reason != SkillCastFailureReason::Cancelled;
		const bool phase_and_failure_match = result.phase == SkillCastPhase::Interrupted
			? result.failure_reason == SkillCastFailureReason::Interrupted
			: result.phase == SkillCastPhase::Cancelled
				? result.failure_reason == SkillCastFailureReason::Cancelled
				: has_cast
					? result.failure_reason == SkillCastFailureReason::None
					: rejection_failure;
		if (!phase_and_failure_match
			|| (has_cast && (!result.cast_id.isValid()
				|| !result.caster_entity_id.isValid() || result.skill_level == 0
				|| result.completes_at_ms < result.started_at_ms
				|| result.server_timestamp_ms < result.started_at_ms))
			|| (!has_cast && result.cast_id.isValid())) return false;

		output.clear();
		output.reserve(CastResultBytes);
		detail::append_u16(output, result.schema_version);
		detail::append_u64(output, result.request_id.value);
		detail::append_u64(output, result.cast_id.value);
		detail::append_u64(output, result.caster_entity_id.value);
		detail::append_u32(output, result.skill_id.value);
		detail::append_u16(output, result.skill_level);
		output.push_back(static_cast<std::uint8_t>(result.phase));
		output.push_back(static_cast<std::uint8_t>(result.failure_reason));
		detail::append_u64(output, static_cast<std::uint64_t>(result.started_at_ms));
		detail::append_u64(output, static_cast<std::uint64_t>(result.completes_at_ms));
		detail::append_u64(output, static_cast<std::uint64_t>(result.server_timestamp_ms));
		detail::append_u64(output, static_cast<std::uint64_t>(result.skill_ready_at_ms));
		detail::append_u64(output, static_cast<std::uint64_t>(result.global_ready_at_ms));
		detail::append_u32(output, static_cast<std::uint32_t>(result.remaining_skill_energy));
		return output.size() == CastResultBytes;
	}

	inline bool EncodeSkillBookRequest(
		RequestId request_id,
		std::uint64_t catalog_fingerprint,
		std::vector<std::uint8_t>& output)
	{
		if (!request_id.isValid() || catalog_fingerprint == 0) return false;
		output.clear();
		output.reserve(SkillBookRequestBytes);
		detail::append_u16(output, SchemaVersion);
		detail::append_u64(output, request_id.value);
		detail::append_u64(output, catalog_fingerprint);
		return output.size() == SkillBookRequestBytes;
	}

	inline bool DecodeSkillBookRequest(
		std::span<const std::uint8_t> input,
		RequestId& request_id,
		std::uint64_t& catalog_fingerprint)
	{
		if (input.size() != SkillBookRequestBytes) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		return detail::read_u16(input, offset, schema)
			&& schema == SchemaVersion
			&& detail::read_u64(input, offset, request_id.value)
			&& detail::read_u64(input, offset, catalog_fingerprint)
			&& offset == input.size()
			&& request_id.isValid()
			&& catalog_fingerprint != 0;
	}

	inline bool IsValidSkillBookResult(const SkillBookWireResult& result)
	{
		if (result.schema_version != SchemaVersion || !result.request_id.isValid()
			|| static_cast<std::uint8_t>(result.code)
				> static_cast<std::uint8_t>(SkillBookResultCode::ServerBusy)
			|| result.server_timestamp_ms < 0 || result.global_ready_at_ms < 0
			|| result.remaining_skill_energy < 0
			|| result.learned_skills.size() > MaximumSkillBookEntries
			|| result.cooldowns.size() > MaximumSkillBookEntries)
		{
			return false;
		}

		if (!result.succeeded())
		{
			return !result.character_id.isValid() && !result.caster_entity_id.isValid()
				&& result.skill_book_revision == 0 && result.cooldown_revision == 0
				&& result.learned_skills.empty() && result.cooldowns.empty();
		}
		if (result.catalog_fingerprint == 0 || !result.character_id.isValid()
			|| !result.caster_entity_id.isValid() || result.skill_book_revision == 0
			|| result.cooldown_revision == 0)
		{
			return false;
		}

		for (std::size_t index = 0; index < result.learned_skills.size(); ++index)
		{
			const LearnedSkillState& learned = result.learned_skills[index];
			if (!learned.skill_id.isValid() || learned.level == 0 || learned.learned_at_ms < 0)
			{
				return false;
			}
			for (std::size_t previous = 0; previous < index; ++previous)
			{
				if (result.learned_skills[previous].skill_id == learned.skill_id) return false;
			}
		}
		for (std::size_t index = 0; index < result.cooldowns.size(); ++index)
		{
			const SkillCooldownState& cooldown = result.cooldowns[index];
			if (!cooldown.skill_id.isValid() || cooldown.maximum_charges == 0
				|| cooldown.available_charges > cooldown.maximum_charges
				|| cooldown.ready_at_ms < 0 || cooldown.next_charge_at_ms < 0)
			{
				return false;
			}
			bool learned = false;
			for (const LearnedSkillState& entry : result.learned_skills)
			{
				if (entry.skill_id == cooldown.skill_id)
				{
					learned = true;
					break;
				}
			}
			if (!learned) return false;
			for (std::size_t previous = 0; previous < index; ++previous)
			{
				if (result.cooldowns[previous].skill_id == cooldown.skill_id) return false;
			}
		}
		return true;
	}

	inline bool EncodeSkillBookResult(
		const SkillBookWireResult& result,
		std::vector<std::uint8_t>& output)
	{
		if (!IsValidSkillBookResult(result)) return false;
		output.clear();
		output.reserve(SkillBookResultHeaderBytes
			+ result.learned_skills.size() * LearnedSkillEntryBytes
			+ result.cooldowns.size() * SkillCooldownEntryBytes);
		detail::append_u16(output, result.schema_version);
		output.push_back(static_cast<std::uint8_t>(result.code));
		output.push_back(0);
		detail::append_u64(output, result.request_id.value);
		detail::append_u64(output, result.catalog_fingerprint);
		detail::append_u64(output, result.character_id.value);
		detail::append_u64(output, result.caster_entity_id.value);
		detail::append_u64(output, result.skill_book_revision);
		detail::append_u64(output, result.cooldown_revision);
		detail::append_u64(output, static_cast<std::uint64_t>(result.server_timestamp_ms));
		detail::append_u64(output, static_cast<std::uint64_t>(result.global_ready_at_ms));
		detail::append_u32(output, static_cast<std::uint32_t>(result.remaining_skill_energy));
		detail::append_u16(output, static_cast<std::uint16_t>(result.learned_skills.size()));
		detail::append_u16(output, static_cast<std::uint16_t>(result.cooldowns.size()));
		for (const LearnedSkillState& learned : result.learned_skills)
		{
			detail::append_u32(output, learned.skill_id.value);
			detail::append_u16(output, learned.level);
			detail::append_u64(output, static_cast<std::uint64_t>(learned.learned_at_ms));
		}
		for (const SkillCooldownState& cooldown : result.cooldowns)
		{
			detail::append_u32(output, cooldown.skill_id.value);
			detail::append_u32(output, cooldown.cooldown_group_id.value);
			detail::append_u16(output, cooldown.available_charges);
			detail::append_u16(output, cooldown.maximum_charges);
			detail::append_u64(output, static_cast<std::uint64_t>(cooldown.ready_at_ms));
			detail::append_u64(output, static_cast<std::uint64_t>(cooldown.next_charge_at_ms));
		}
		return output.size() == SkillBookResultHeaderBytes
			+ result.learned_skills.size() * LearnedSkillEntryBytes
			+ result.cooldowns.size() * SkillCooldownEntryBytes;
	}

	inline bool DecodeSkillBookResult(
		std::span<const std::uint8_t> input,
		SkillBookWireResult& result)
	{
		if (input.size() < SkillBookResultHeaderBytes) return false;
		result = SkillBookWireResult{};
		std::size_t offset = 0;
		std::uint8_t code = 0;
		std::uint64_t character_id = 0;
		std::uint64_t caster_entity_id = 0;
		std::uint32_t remaining_energy = 0;
		std::uint16_t learned_count = 0;
		std::uint16_t cooldown_count = 0;
		if (!detail::read_u16(input, offset, result.schema_version)) return false;
		code = input[offset++];
		if (input[offset++] != 0
			|| !detail::read_u64(input, offset, result.request_id.value)
			|| !detail::read_u64(input, offset, result.catalog_fingerprint)
			|| !detail::read_u64(input, offset, character_id)
			|| !detail::read_u64(input, offset, caster_entity_id)
			|| !detail::read_u64(input, offset, result.skill_book_revision)
			|| !detail::read_u64(input, offset, result.cooldown_revision)) return false;
		std::uint64_t server_timestamp = 0;
		std::uint64_t global_ready_at = 0;
		if (!detail::read_u64(input, offset, server_timestamp)
			|| !detail::read_u64(input, offset, global_ready_at)
			|| !detail::read_u32(input, offset, remaining_energy)
			|| !detail::read_u16(input, offset, learned_count)
			|| !detail::read_u16(input, offset, cooldown_count)
			|| learned_count > MaximumSkillBookEntries
			|| cooldown_count > MaximumSkillBookEntries
			|| input.size() != SkillBookResultHeaderBytes
				+ static_cast<std::size_t>(learned_count) * LearnedSkillEntryBytes
				+ static_cast<std::size_t>(cooldown_count) * SkillCooldownEntryBytes)
		{
			return false;
		}
		result.code = static_cast<SkillBookResultCode>(code);
		result.synthetic_failure = false;
		result.character_id = CharacterId{character_id};
		result.caster_entity_id = EntityId{caster_entity_id};
		result.server_timestamp_ms = static_cast<TimestampMs>(server_timestamp);
		result.global_ready_at_ms = static_cast<TimestampMs>(global_ready_at);
		result.remaining_skill_energy = static_cast<std::int32_t>(remaining_energy);
		result.learned_skills.reserve(learned_count);
		for (std::uint16_t index = 0; index < learned_count; ++index)
		{
			std::uint32_t skill_id = 0;
			std::uint16_t level = 0;
			std::uint64_t learned_at = 0;
			if (!detail::read_u32(input, offset, skill_id)
				|| !detail::read_u16(input, offset, level)
				|| !detail::read_u64(input, offset, learned_at)) return false;
			result.learned_skills.push_back({
				SkillId{skill_id}, level, static_cast<TimestampMs>(learned_at)});
		}
		result.cooldowns.reserve(cooldown_count);
		for (std::uint16_t index = 0; index < cooldown_count; ++index)
		{
			std::uint32_t skill_id = 0;
			std::uint32_t cooldown_group_id = 0;
			std::uint16_t available_charges = 0;
			std::uint16_t maximum_charges = 0;
			std::uint64_t ready_at = 0;
			std::uint64_t next_charge_at = 0;
			if (!detail::read_u32(input, offset, skill_id)
				|| !detail::read_u32(input, offset, cooldown_group_id)
				|| !detail::read_u16(input, offset, available_charges)
				|| !detail::read_u16(input, offset, maximum_charges)
				|| !detail::read_u64(input, offset, ready_at)
				|| !detail::read_u64(input, offset, next_charge_at)) return false;
			result.cooldowns.push_back({SkillId{skill_id}, CooldownGroupId{cooldown_group_id},
				available_charges, maximum_charges, static_cast<TimestampMs>(ready_at),
				static_cast<TimestampMs>(next_charge_at)});
		}
		return offset == input.size() && IsValidSkillBookResult(result);
	}

	inline bool IsValidSkillBookMutationRequest(
		const SkillBookMutationWireRequest& request)
	{
		if (request.schema_version != SchemaVersion
			|| !request.request_id.isValid()
			|| request.catalog_fingerprint == 0
			|| request.expected_skill_book_revision == 0
			|| !request.skill_id.isValid())
		{
			return false;
		}
		switch (request.operation)
		{
		case SkillBookMutationOperation::Learn:
			return request.expected_current_level == 0;
		case SkillBookMutationOperation::Upgrade:
			return request.expected_current_level != 0;
		}
		return false;
	}

	inline bool EncodeSkillBookMutationRequest(
		const SkillBookMutationWireRequest& request,
		std::vector<std::uint8_t>& output)
	{
		if (!IsValidSkillBookMutationRequest(request)) return false;
		output.clear();
		output.reserve(SkillBookMutationRequestBytes);
		detail::append_u16(output, request.schema_version);
		output.push_back(static_cast<std::uint8_t>(request.operation));
		output.push_back(0);
		detail::append_u64(output, request.request_id.value);
		detail::append_u64(output, request.catalog_fingerprint);
		detail::append_u64(output, request.expected_skill_book_revision);
		detail::append_u32(output, request.skill_id.value);
		detail::append_u16(output, request.expected_current_level);
		detail::append_u16(output, 0);
		return output.size() == SkillBookMutationRequestBytes;
	}

	inline bool DecodeSkillBookMutationRequest(
		std::span<const std::uint8_t> input,
		SkillBookMutationWireRequest& request)
	{
		if (input.size() != SkillBookMutationRequestBytes) return false;
		request = {};
		std::size_t offset = 0;
		std::uint8_t operation = 0;
		std::uint16_t reserved = 0;
		std::uint32_t skill_id = 0;
		if (!detail::read_u16(input, offset, request.schema_version)
			|| offset + 2 > input.size()) return false;
		operation = input[offset++];
		if (input[offset++] != 0
			|| !detail::read_u64(input, offset, request.request_id.value)
			|| !detail::read_u64(input, offset, request.catalog_fingerprint)
			|| !detail::read_u64(input, offset,
				request.expected_skill_book_revision)
			|| !detail::read_u32(input, offset, skill_id)
			|| !detail::read_u16(input, offset, request.expected_current_level)
			|| !detail::read_u16(input, offset, reserved)
			|| reserved != 0)
		{
			return false;
		}
		request.operation = static_cast<SkillBookMutationOperation>(operation);
		request.skill_id = SkillId{skill_id};
		return offset == input.size() && IsValidSkillBookMutationRequest(request);
	}

	inline bool IsValidSkillBookMutationResult(
		const SkillBookMutationWireResult& result)
	{
		if (result.schema_version != SchemaVersion
			|| !result.request_id.isValid()
			|| result.catalog_fingerprint == 0
			|| !result.skill_id.isValid()
			|| result.server_timestamp_ms < 0
			|| static_cast<std::uint8_t>(result.operation)
				< static_cast<std::uint8_t>(SkillBookMutationOperation::Learn)
			|| static_cast<std::uint8_t>(result.operation)
				> static_cast<std::uint8_t>(SkillBookMutationOperation::Upgrade)
			|| static_cast<std::uint8_t>(result.code)
				> static_cast<std::uint8_t>(
					SkillBookMutationResultCode::PersistenceFailed))
		{
			return false;
		}
		if (result.learned_at_ms < 0
			|| (result.result_level == 0 && result.learned_at_ms != 0))
		{
			return false;
		}
		if (result.succeeded())
		{
			return result.authoritative_skill_book_revision != 0
				&& result.result_level != 0;
		}
		return true;
	}

	inline bool EncodeSkillBookMutationResult(
		const SkillBookMutationWireResult& result,
		std::vector<std::uint8_t>& output)
	{
		if (!IsValidSkillBookMutationResult(result)) return false;
		output.clear();
		output.reserve(SkillBookMutationResultBytes);
		detail::append_u16(output, result.schema_version);
		output.push_back(static_cast<std::uint8_t>(result.code));
		output.push_back(static_cast<std::uint8_t>(result.operation));
		detail::append_u16(output, 0);
		detail::append_u64(output, result.request_id.value);
		detail::append_u64(output, result.catalog_fingerprint);
		detail::append_u64(output, result.authoritative_skill_book_revision);
		detail::append_u32(output, result.skill_id.value);
		detail::append_u16(output, result.result_level);
		detail::append_u16(output, 0);
		detail::append_u64(output,
			static_cast<std::uint64_t>(result.learned_at_ms));
		detail::append_u64(output,
			static_cast<std::uint64_t>(result.server_timestamp_ms));
		return output.size() == SkillBookMutationResultBytes;
	}

	inline bool DecodeSkillBookMutationResult(
		std::span<const std::uint8_t> input,
		SkillBookMutationWireResult& result)
	{
		if (input.size() != SkillBookMutationResultBytes) return false;
		result = {};
		std::size_t offset = 0;
		std::uint8_t code = 0;
		std::uint8_t operation = 0;
		std::uint16_t reserved = 0;
		std::uint32_t skill_id = 0;
		std::uint64_t learned_at = 0;
		std::uint64_t server_timestamp = 0;
		if (!detail::read_u16(input, offset, result.schema_version)
			|| offset + 2 > input.size()) return false;
		code = input[offset++];
		operation = input[offset++];
		if (!detail::read_u16(input, offset, reserved) || reserved != 0
			|| !detail::read_u64(input, offset, result.request_id.value)
			|| !detail::read_u64(input, offset, result.catalog_fingerprint)
			|| !detail::read_u64(input, offset,
				result.authoritative_skill_book_revision)
			|| !detail::read_u32(input, offset, skill_id)
			|| !detail::read_u16(input, offset, result.result_level)
			|| !detail::read_u16(input, offset, reserved) || reserved != 0
			|| !detail::read_u64(input, offset, learned_at)
			|| !detail::read_u64(input, offset, server_timestamp))
		{
			return false;
		}
		result.code = static_cast<SkillBookMutationResultCode>(code);
		result.operation = static_cast<SkillBookMutationOperation>(operation);
		result.skill_id = SkillId{skill_id};
		result.learned_at_ms = static_cast<TimestampMs>(learned_at);
		result.server_timestamp_ms = static_cast<TimestampMs>(server_timestamp);
		result.synthetic_failure = false;
		return offset == input.size() && IsValidSkillBookMutationResult(result);
	}
}
