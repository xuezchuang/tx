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
	inline constexpr std::size_t CastRequestBytes = 48;
	inline constexpr std::size_t CastResultBytes = 78;
	inline constexpr double DirectionScale = 1'000'000.0;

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
			|| failure > static_cast<std::uint8_t>(SkillCastFailureReason::ServerBusy)) return false;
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
				> static_cast<std::uint8_t>(SkillCastFailureReason::ServerBusy)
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
}
