#pragma once

#include "SkillEventWireProtocol.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace mmo::skill_event_wire::v2
{
	inline constexpr std::uint16_t SchemaVersion = 2;
	inline constexpr std::size_t MaximumFragmentEvents = 32;
	inline constexpr std::size_t MaximumFragments = 8;
	inline constexpr std::size_t MaximumTransactionEvents =
		MaximumFragmentEvents * MaximumFragments;
	inline constexpr std::size_t RuntimeEventEntryBytes = 224;
	inline constexpr std::size_t RuntimeEventBatchHeaderBytes = 80;
	inline constexpr std::size_t RecoveryRequestBytes = 64;
	inline constexpr std::size_t RecoveryResponseBytes = 72;
	inline constexpr std::size_t MaximumEventBatchPayloadBytes =
		RuntimeEventBatchHeaderBytes
		+ MaximumFragmentEvents * RuntimeEventEntryBytes;
	inline constexpr std::size_t MaximumPayloadBytes =
		MaximumEventBatchPayloadBytes;

	static_assert(MaximumEventBatchPayloadBytes == 7'248);
	static_assert(MaximumPayloadBytes
		<= std::numeric_limits<std::uint16_t>::max());

	enum class RecoveryOperation : std::uint8_t
	{
		BindBaseline = 1,
		RecoverGap = 2
	};

	enum class RecoveryResultCode : std::uint8_t
	{
		Success = 0,
		InvalidRequest = 1,
		VersionMismatch = 2,
		SessionUnavailable = 3,
		ServerBusy = 4,
		SequenceAhead = 5,
		IdentityMismatch = 6,
		FullResyncRequired = 7
	};

	enum class RecoveryDisposition : std::uint8_t
	{
		None = 0,
		BaselineEstablished = 1,
		NoChange = 2,
		FullResyncBarrier = 3
	};

	enum class RecoveryResyncScope : std::uint8_t
	{
		None = 0,
		WorldSession = 1
	};

	struct RuntimeIdentity
	{
		std::uint64_t session_id{};
		CharacterId character_id{};
		WorldInstanceId world_instance_id{};

		[[nodiscard]] bool isValid() const noexcept
		{
			return session_id != 0 && character_id.isValid()
				&& world_instance_id.isValid();
		}
	};

	struct RuntimeEvent
	{
		skill_event_wire::RuntimeEvent base{};
		CooldownGroupId cooldown_group_id{};
		std::uint16_t available_charges{};
		std::uint16_t maximum_charges{};
		TimestampMs skill_ready_at_ms{};
		TimestampMs next_charge_at_ms{};
		TimestampMs global_ready_at_ms{};
	};

	struct RuntimeEventBatch
	{
		RuntimeIdentity identity{};
		std::uint64_t base_runtime_revision{};
		std::uint64_t runtime_revision{};
		std::uint64_t first_sequence{};
		std::uint64_t latest_sequence{};
		TimestampMs server_timestamp_ms{};
		std::uint16_t fragment_index{};
		std::uint16_t fragment_count{1};
		std::uint16_t total_event_count{};
		std::vector<RuntimeEvent> events{};
	};

	struct RuntimeEventTransaction
	{
		RuntimeIdentity identity{};
		std::uint64_t base_runtime_revision{};
		std::uint64_t runtime_revision{};
		std::uint64_t first_sequence{};
		std::uint64_t latest_sequence{};
		TimestampMs server_timestamp_ms{};
		std::vector<RuntimeEvent> events{};
	};

	struct RecoveryRequest
	{
		RecoveryOperation operation{RecoveryOperation::BindBaseline};
		RequestId request_id{};
		RuntimeIdentity identity{};
		std::uint64_t last_applied_sequence{};
		std::uint64_t known_runtime_revision{};
		std::uint64_t barrier_id{};
	};

	struct RecoveryResponse
	{
		RecoveryResultCode code{RecoveryResultCode::InvalidRequest};
		RecoveryDisposition disposition{RecoveryDisposition::None};
		RecoveryResyncScope resync_scope{RecoveryResyncScope::None};
		RequestId request_id{};
		RuntimeIdentity identity{};
		std::uint64_t server_sequence{};
		std::uint64_t server_runtime_revision{};
		TimestampMs server_timestamp_ms{};
		std::uint64_t barrier_id{};

		[[nodiscard]] bool succeeded() const noexcept
		{
			return code == RecoveryResultCode::Success;
		}
	};

	namespace detail
	{
		[[nodiscard]] inline bool runtime_position_is_valid(
			const std::uint64_t sequence,
			const std::uint64_t revision) noexcept
		{
			if (revision == 0) return false;
			if (sequence == 0) return revision == 1;
			const std::uint64_t transaction_count = revision - 1;
			const std::uint64_t minimum_transaction_count =
				sequence / MaximumTransactionEvents
				+ (sequence % MaximumTransactionEvents != 0 ? 1 : 0);
			return transaction_count >= minimum_transaction_count
				&& transaction_count <= sequence;
		}

		[[nodiscard]] inline bool identities_match(
			const RuntimeIdentity& left,
			const RuntimeIdentity& right) noexcept
		{
			return left.session_id == right.session_id
				&& left.character_id == right.character_id
				&& left.world_instance_id == right.world_instance_id;
		}

		[[nodiscard]] inline bool cooldown_tail_is_zero(
			const RuntimeEvent& event) noexcept
		{
			return !event.cooldown_group_id.isValid()
				&& event.available_charges == 0
				&& event.maximum_charges == 0
				&& event.skill_ready_at_ms == 0
				&& event.next_charge_at_ms == 0
				&& event.global_ready_at_ms == 0;
		}

		[[nodiscard]] inline bool cooldown_tail_is_valid(
			const RuntimeEvent& event) noexcept
		{
			if (event.skill_ready_at_ms < 0 || event.next_charge_at_ms < 0
				|| event.global_ready_at_ms < 0
				|| event.maximum_charges == 0
				|| event.available_charges > event.maximum_charges) return false;
			if (event.available_charges < event.maximum_charges)
				return event.next_charge_at_ms >= event.base.occurred_at_ms;
			return event.next_charge_at_ms == 0;
		}

		[[nodiscard]] inline bool cooldown_event_is_valid(
			const RuntimeEvent& event) noexcept
		{
			const skill_event_wire::RuntimeEvent& base = event.base;
			return base.sequence != 0 && base.occurred_at_ms >= 0
				&& base.type == RuntimeEventType::CooldownChanged
				&& skill_event_wire::detail::amounts_are_canonical(base)
				&& skill_event_wire::detail::common_unused_enums_are_zero(base)
				&& skill_event_wire::detail::combat_unused_enums_are_zero(base)
				&& !base.flag
				&& skill_event_wire::detail::is_valid_entity_ref(
					base.source_entity_id, base.source_entity_kind)
				&& skill_event_wire::detail::is_zero_entity_ref(
					base.target_entity_id, base.target_entity_kind)
				&& base.cast_id.isValid() && !base.request_id.isValid()
				&& base.skill_id.isValid() && base.skill_level != 0
				&& skill_event_wire::detail::target_is_zero(base.target)
				&& skill_event_wire::detail::status_fields_are_zero(base)
				&& skill_event_wire::detail::amounts_are_zero(base)
				&& cooldown_tail_is_valid(event);
		}

		[[nodiscard]] inline bool event_is_valid(
			const RuntimeEvent& event) noexcept
		{
			if (event.base.occurred_at_ms <= 0) return false;
			if (event.base.type == RuntimeEventType::CooldownChanged)
				return cooldown_event_is_valid(event);
			return skill_event_wire::IsValidRuntimeEvent(event.base)
				&& cooldown_tail_is_zero(event);
		}

		[[nodiscard]] inline bool fragment_shape_is_valid(
			const RuntimeEventBatch& batch) noexcept
		{
			if (batch.events.empty()
				|| batch.events.size() > MaximumFragmentEvents
				|| batch.fragment_count == 0
				|| batch.fragment_count > MaximumFragments
				|| batch.fragment_index >= batch.fragment_count
				|| batch.total_event_count == 0
				|| batch.total_event_count > MaximumTransactionEvents) return false;
			const std::uint16_t expected_fragments =
				static_cast<std::uint16_t>((batch.total_event_count
					+ MaximumFragmentEvents - 1) / MaximumFragmentEvents);
			if (batch.fragment_count != expected_fragments) return false;
			const std::size_t consumed =
				static_cast<std::size_t>(batch.fragment_index)
				* MaximumFragmentEvents;
			const std::size_t expected_count = std::min(
				MaximumFragmentEvents,
				static_cast<std::size_t>(batch.total_event_count) - consumed);
			return batch.events.size() == expected_count;
		}

		[[nodiscard]] inline bool batch_is_valid(
			const RuntimeEventBatch& batch) noexcept
		{
			if (!batch.identity.isValid() || !fragment_shape_is_valid(batch)
				|| batch.base_runtime_revision == 0
				|| batch.base_runtime_revision
					== std::numeric_limits<std::uint64_t>::max()
				|| batch.runtime_revision != batch.base_runtime_revision + 1
				|| batch.first_sequence == 0
				|| batch.server_timestamp_ms <= 0
				|| batch.first_sequence
					> std::numeric_limits<std::uint64_t>::max()
						- (batch.total_event_count - 1)
				|| batch.latest_sequence != batch.first_sequence
					+ batch.total_event_count - 1
				|| !runtime_position_is_valid(
					batch.first_sequence - 1,
					batch.base_runtime_revision)
				|| !runtime_position_is_valid(
					batch.latest_sequence,
					batch.runtime_revision)) return false;
			const std::uint64_t fragment_sequence_offset =
				static_cast<std::uint64_t>(batch.fragment_index)
					* MaximumFragmentEvents;
			for (std::size_t index = 0; index < batch.events.size(); ++index)
			{
				const RuntimeEvent& event = batch.events[index];
				const std::uint64_t expected = batch.first_sequence
					+ fragment_sequence_offset + index;
				if (!event_is_valid(event) || event.base.sequence != expected
					|| event.base.occurred_at_ms > batch.server_timestamp_ms)
					return false;
				if (index != 0 && batch.events[index - 1].base.occurred_at_ms
					> event.base.occurred_at_ms) return false;
			}
			return true;
		}

		inline void append_event(std::vector<std::uint8_t>& output,
			const RuntimeEvent& event)
		{
			skill_event_wire::detail::append_event(output, event.base);
			skill_event_wire::detail::append_u32(
				output, event.cooldown_group_id.value);
			skill_event_wire::detail::append_u16(
				output, event.available_charges);
			skill_event_wire::detail::append_u16(
				output, event.maximum_charges);
			skill_event_wire::detail::append_u64(output,
				static_cast<std::uint64_t>(event.skill_ready_at_ms));
			skill_event_wire::detail::append_u64(output,
				static_cast<std::uint64_t>(event.next_charge_at_ms));
			skill_event_wire::detail::append_u64(output,
				static_cast<std::uint64_t>(event.global_ready_at_ms));
		}

		inline bool read_event(std::span<const std::uint8_t> input,
			std::size_t& offset, RuntimeEvent& event)
		{
			const std::size_t start = offset;
			std::uint32_t cooldown_group = 0;
			std::uint64_t skill_ready = 0;
			std::uint64_t next_charge = 0;
			std::uint64_t global_ready = 0;
			event = {};
			if (!skill_event_wire::detail::read_event_fields(
					input, offset, event.base)
				|| !skill_event_wire::detail::read_u32(
					input, offset, cooldown_group)
				|| !skill_event_wire::detail::read_u16(
					input, offset, event.available_charges)
				|| !skill_event_wire::detail::read_u16(
					input, offset, event.maximum_charges)
				|| !skill_event_wire::detail::read_u64(
					input, offset, skill_ready)
				|| !skill_event_wire::detail::read_u64(
					input, offset, next_charge)
				|| !skill_event_wire::detail::read_u64(
					input, offset, global_ready)) return false;
			event.cooldown_group_id = CooldownGroupId{cooldown_group};
			event.skill_ready_at_ms = static_cast<TimestampMs>(skill_ready);
			event.next_charge_at_ms = static_cast<TimestampMs>(next_charge);
			event.global_ready_at_ms = static_cast<TimestampMs>(global_ready);
			return offset - start == RuntimeEventEntryBytes
				&& event_is_valid(event);
		}

		[[nodiscard]] inline bool recovery_operation_is_valid(
			const RecoveryOperation operation) noexcept
		{
			return operation == RecoveryOperation::BindBaseline
				|| operation == RecoveryOperation::RecoverGap;
		}

		[[nodiscard]] inline bool recovery_request_is_valid(
			const RecoveryRequest& request) noexcept
		{
			if (!recovery_operation_is_valid(request.operation)
				|| !request.request_id.isValid()
				|| !request.identity.character_id.isValid()
				|| !request.identity.world_instance_id.isValid()) return false;
			if (request.operation == RecoveryOperation::BindBaseline)
			{
				// A world-session barrier can only be cleared by a confirmed new
				// world-entry boundary. BindBaseline never consumes that barrier.
				return request.identity.session_id == 0
					&& request.last_applied_sequence == 0
					&& request.known_runtime_revision == 0
					&& request.barrier_id == 0;
			}
			return request.identity.session_id != 0
				&& runtime_position_is_valid(
					request.last_applied_sequence,
					request.known_runtime_revision)
				&& request.barrier_id == 0;
		}

		[[nodiscard]] inline bool recovery_response_is_valid(
			const RecoveryResponse& response) noexcept
		{
			if (!response.request_id.isValid()
				|| response.code > RecoveryResultCode::FullResyncRequired
				|| response.disposition > RecoveryDisposition::FullResyncBarrier
				|| response.resync_scope
					> RecoveryResyncScope::WorldSession) return false;
			if (response.disposition
				== RecoveryDisposition::BaselineEstablished)
			{
				return response.code == RecoveryResultCode::Success
					&& response.resync_scope == RecoveryResyncScope::None
					&& response.identity.isValid()
					&& response.server_sequence == 0
					&& response.server_runtime_revision == 1
					&& response.server_timestamp_ms > 0
					&& response.barrier_id == 0;
			}
			if (response.disposition == RecoveryDisposition::NoChange)
			{
				return response.code == RecoveryResultCode::Success
					&& response.resync_scope == RecoveryResyncScope::None
					&& response.identity.isValid()
					&& runtime_position_is_valid(
						response.server_sequence,
						response.server_runtime_revision)
					&& response.server_timestamp_ms > 0
					&& response.barrier_id == 0;
			}
			if (response.disposition
				== RecoveryDisposition::FullResyncBarrier)
			{
				return response.code
						== RecoveryResultCode::FullResyncRequired
					&& response.resync_scope
						== RecoveryResyncScope::WorldSession
					&& response.identity.isValid()
					&& response.server_sequence == 0
					&& response.server_runtime_revision == 0
					&& response.server_timestamp_ms > 0
					&& response.barrier_id != 0;
			}
			return response.disposition == RecoveryDisposition::None
				&& response.code != RecoveryResultCode::Success
				&& response.code != RecoveryResultCode::FullResyncRequired
				&& response.resync_scope == RecoveryResyncScope::None
				&& response.identity.session_id == 0
				&& !response.identity.character_id.isValid()
				&& !response.identity.world_instance_id.isValid()
				&& response.server_sequence == 0
				&& response.server_runtime_revision == 0
				&& response.server_timestamp_ms == 0
				&& response.barrier_id == 0;
		}
	}

	[[nodiscard]] inline bool IsValidRuntimeEvent(
		const RuntimeEvent& event) noexcept
	{
		return detail::event_is_valid(event);
	}

	[[nodiscard]] inline bool AssembleRuntimeEventTransaction(
		const std::span<const RuntimeEventBatch> fragments,
		RuntimeEventTransaction& transaction)
	{
		transaction = {};
		if (fragments.empty() || fragments.size() > MaximumFragments)
			return false;
		const RuntimeEventBatch& reference = fragments.front();
		if (!detail::batch_is_valid(reference)
			|| fragments.size() != reference.fragment_count) return false;

		RuntimeEventTransaction staged;
		staged.identity = reference.identity;
		staged.base_runtime_revision = reference.base_runtime_revision;
		staged.runtime_revision = reference.runtime_revision;
		staged.first_sequence = reference.first_sequence;
		staged.latest_sequence = reference.latest_sequence;
		staged.server_timestamp_ms = reference.server_timestamp_ms;
		staged.events.reserve(reference.total_event_count);
		TimestampMs previous_occurred_at_ms = 0;
		for (std::uint16_t index = 0; index < reference.fragment_count; ++index)
		{
			const RuntimeEventBatch& fragment = fragments[index];
			if (!detail::batch_is_valid(fragment)
				|| fragment.fragment_index != index
				|| !detail::identities_match(
					fragment.identity, reference.identity)
				|| fragment.base_runtime_revision
					!= reference.base_runtime_revision
				|| fragment.runtime_revision != reference.runtime_revision
				|| fragment.first_sequence != reference.first_sequence
				|| fragment.latest_sequence != reference.latest_sequence
				|| fragment.server_timestamp_ms
					!= reference.server_timestamp_ms
				|| fragment.fragment_count != reference.fragment_count
				|| fragment.total_event_count
					!= reference.total_event_count) return false;
			for (const RuntimeEvent& event : fragment.events)
			{
				if (previous_occurred_at_ms > event.base.occurred_at_ms)
					return false;
				previous_occurred_at_ms = event.base.occurred_at_ms;
				staged.events.push_back(event);
			}
		}
		if (staged.events.size() != reference.total_event_count
			|| staged.events.front().base.sequence
				!= reference.first_sequence
			|| staged.events.back().base.sequence
				!= reference.latest_sequence) return false;
		transaction = std::move(staged);
		return true;
	}

	[[nodiscard]] inline bool IsValidRecoveryResponseForRequest(
		const RecoveryRequest& request,
		const RecoveryResponse& response) noexcept
	{
		if (!detail::recovery_request_is_valid(request)
			|| !detail::recovery_response_is_valid(response)
			|| request.request_id != response.request_id) return false;
		if (response.disposition == RecoveryDisposition::None) return true;
		if (response.disposition
			== RecoveryDisposition::BaselineEstablished)
		{
			return request.operation == RecoveryOperation::BindBaseline
				&& response.identity.character_id
					== request.identity.character_id
				&& response.identity.world_instance_id
					== request.identity.world_instance_id;
		}
		if (response.disposition == RecoveryDisposition::FullResyncBarrier
			&& request.operation == RecoveryOperation::BindBaseline)
		{
			// If the first baseline reply was lost after Game had already begun
			// publishing, a later Bind cannot safely skip those events.  Permit a
			// world-session barrier as the fail-closed response without requiring
			// the zero-session Bind identity to equal the established session.
			return response.identity.character_id
					== request.identity.character_id
				&& response.identity.world_instance_id
					== request.identity.world_instance_id;
		}
		if (request.operation != RecoveryOperation::RecoverGap
			|| !detail::identities_match(
				request.identity, response.identity)) return false;
		if (response.disposition == RecoveryDisposition::NoChange)
		{
			return response.server_sequence
					== request.last_applied_sequence
				&& response.server_runtime_revision
					== request.known_runtime_revision;
		}
		return response.disposition
			== RecoveryDisposition::FullResyncBarrier;
	}

	inline bool EncodeRuntimeEventBatch(const RuntimeEventBatch& batch,
		std::vector<std::uint8_t>& output)
	{
		output.clear();
		if (!detail::batch_is_valid(batch)) return false;
		const std::size_t payload_size = RuntimeEventBatchHeaderBytes
			+ batch.events.size() * RuntimeEventEntryBytes;
		if (payload_size > MaximumPayloadBytes) return false;
		output.reserve(payload_size);
		skill_event_wire::detail::append_u16(output, SchemaVersion);
		skill_event_wire::detail::append_u16(output, 0);
		skill_event_wire::detail::append_u16(
			output, static_cast<std::uint16_t>(batch.events.size()));
		skill_event_wire::detail::append_u16(output, batch.fragment_index);
		skill_event_wire::detail::append_u16(output, batch.fragment_count);
		skill_event_wire::detail::append_u16(output, batch.total_event_count);
		skill_event_wire::detail::append_u32(output, 0);
		skill_event_wire::detail::append_u64(output, batch.identity.session_id);
		skill_event_wire::detail::append_u64(
			output, batch.identity.character_id.value);
		skill_event_wire::detail::append_u64(
			output, batch.identity.world_instance_id.value);
		skill_event_wire::detail::append_u64(
			output, batch.base_runtime_revision);
		skill_event_wire::detail::append_u64(output, batch.runtime_revision);
		skill_event_wire::detail::append_u64(output, batch.first_sequence);
		skill_event_wire::detail::append_u64(output, batch.latest_sequence);
		skill_event_wire::detail::append_u64(
			output, static_cast<std::uint64_t>(batch.server_timestamp_ms));
		for (const RuntimeEvent& event : batch.events)
			detail::append_event(output, event);
		return output.size() == payload_size;
	}

	inline bool DecodeRuntimeEventBatch(std::span<const std::uint8_t> input,
		RuntimeEventBatch& batch)
	{
		batch = {};
		if (input.size() < RuntimeEventBatchHeaderBytes
			|| input.size() > MaximumPayloadBytes) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		std::uint16_t flags = 0;
		std::uint16_t count = 0;
		std::uint32_t reserved = 0;
		std::uint64_t character_id = 0;
		std::uint64_t world_instance_id = 0;
		std::uint64_t server_timestamp = 0;
		if (!skill_event_wire::detail::read_u16(input, offset, schema)
			|| !skill_event_wire::detail::read_u16(input, offset, flags)
			|| !skill_event_wire::detail::read_u16(input, offset, count)
			|| !skill_event_wire::detail::read_u16(
				input, offset, batch.fragment_index)
			|| !skill_event_wire::detail::read_u16(
				input, offset, batch.fragment_count)
			|| !skill_event_wire::detail::read_u16(
				input, offset, batch.total_event_count)
			|| !skill_event_wire::detail::read_u32(input, offset, reserved)
			|| !skill_event_wire::detail::read_u64(
				input, offset, batch.identity.session_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, character_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, world_instance_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, batch.base_runtime_revision)
			|| !skill_event_wire::detail::read_u64(
				input, offset, batch.runtime_revision)
			|| !skill_event_wire::detail::read_u64(
				input, offset, batch.first_sequence)
			|| !skill_event_wire::detail::read_u64(
				input, offset, batch.latest_sequence)
			|| !skill_event_wire::detail::read_u64(
				input, offset, server_timestamp)
			|| schema != SchemaVersion || flags != 0 || reserved != 0
			|| count == 0 || count > MaximumFragmentEvents
			|| input.size() != RuntimeEventBatchHeaderBytes
				+ static_cast<std::size_t>(count) * RuntimeEventEntryBytes)
			return false;
		batch.identity.character_id = CharacterId{character_id};
		batch.identity.world_instance_id = WorldInstanceId{world_instance_id};
		batch.server_timestamp_ms = static_cast<TimestampMs>(server_timestamp);
		batch.events.reserve(count);
		for (std::uint16_t index = 0; index < count; ++index)
		{
			RuntimeEvent event;
			if (!detail::read_event(input, offset, event)) return false;
			batch.events.push_back(std::move(event));
		}
		std::vector<std::uint8_t> canonical;
		return offset == input.size() && detail::batch_is_valid(batch)
			&& EncodeRuntimeEventBatch(batch, canonical)
			&& canonical.size() == input.size()
			&& std::equal(canonical.begin(), canonical.end(), input.begin());
	}

	inline bool EncodeRecoveryRequest(const RecoveryRequest& request,
		std::vector<std::uint8_t>& output)
	{
		output.clear();
		if (!detail::recovery_request_is_valid(request)) return false;
		output.reserve(RecoveryRequestBytes);
		skill_event_wire::detail::append_u16(output, SchemaVersion);
		output.push_back(static_cast<std::uint8_t>(request.operation));
		output.push_back(0);
		skill_event_wire::detail::append_u32(output, 0);
		skill_event_wire::detail::append_u64(output, request.request_id.value);
		skill_event_wire::detail::append_u64(output, request.identity.session_id);
		skill_event_wire::detail::append_u64(
			output, request.identity.character_id.value);
		skill_event_wire::detail::append_u64(
			output, request.identity.world_instance_id.value);
		skill_event_wire::detail::append_u64(
			output, request.last_applied_sequence);
		skill_event_wire::detail::append_u64(
			output, request.known_runtime_revision);
		skill_event_wire::detail::append_u64(output, request.barrier_id);
		return output.size() == RecoveryRequestBytes;
	}

	inline bool DecodeRecoveryRequest(std::span<const std::uint8_t> input,
		RecoveryRequest& request)
	{
		request = {};
		if (input.size() != RecoveryRequestBytes) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		std::uint32_t reserved = 0;
		std::uint64_t request_id = 0;
		std::uint64_t character_id = 0;
		std::uint64_t world_instance_id = 0;
		if (!skill_event_wire::detail::read_u16(input, offset, schema)
			|| offset + 2 > input.size()) return false;
		request.operation = static_cast<RecoveryOperation>(input[offset++]);
		const std::uint8_t flags = input[offset++];
		if (!skill_event_wire::detail::read_u32(input, offset, reserved)
			|| !skill_event_wire::detail::read_u64(input, offset, request_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, request.identity.session_id)
			|| !skill_event_wire::detail::read_u64(input, offset, character_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, world_instance_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, request.last_applied_sequence)
			|| !skill_event_wire::detail::read_u64(
				input, offset, request.known_runtime_revision)
			|| !skill_event_wire::detail::read_u64(
				input, offset, request.barrier_id)
			|| schema != SchemaVersion || flags != 0 || reserved != 0)
			return false;
		request.request_id = RequestId{request_id};
		request.identity.character_id = CharacterId{character_id};
		request.identity.world_instance_id = WorldInstanceId{world_instance_id};
		std::vector<std::uint8_t> canonical;
		return offset == input.size()
			&& detail::recovery_request_is_valid(request)
			&& EncodeRecoveryRequest(request, canonical)
			&& std::equal(canonical.begin(), canonical.end(), input.begin());
	}

	inline bool EncodeRecoveryResponse(const RecoveryResponse& response,
		std::vector<std::uint8_t>& output)
	{
		output.clear();
		if (!detail::recovery_response_is_valid(response)) return false;
		output.reserve(RecoveryResponseBytes);
		skill_event_wire::detail::append_u16(output, SchemaVersion);
		output.push_back(static_cast<std::uint8_t>(response.code));
		output.push_back(static_cast<std::uint8_t>(response.disposition));
		output.push_back(static_cast<std::uint8_t>(response.resync_scope));
		output.push_back(0);
		skill_event_wire::detail::append_u16(output, 0);
		skill_event_wire::detail::append_u64(output, response.request_id.value);
		skill_event_wire::detail::append_u64(output, response.identity.session_id);
		skill_event_wire::detail::append_u64(
			output, response.identity.character_id.value);
		skill_event_wire::detail::append_u64(
			output, response.identity.world_instance_id.value);
		skill_event_wire::detail::append_u64(
			output, response.server_sequence);
		skill_event_wire::detail::append_u64(
			output, response.server_runtime_revision);
		skill_event_wire::detail::append_u64(output,
			static_cast<std::uint64_t>(response.server_timestamp_ms));
		skill_event_wire::detail::append_u64(output, response.barrier_id);
		return output.size() == RecoveryResponseBytes;
	}

	inline bool DecodeRecoveryResponse(std::span<const std::uint8_t> input,
		RecoveryResponse& response)
	{
		response = {};
		if (input.size() != RecoveryResponseBytes) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		std::uint16_t reserved = 0;
		std::uint64_t request_id = 0;
		std::uint64_t character_id = 0;
		std::uint64_t world_instance_id = 0;
		std::uint64_t server_timestamp = 0;
		if (!skill_event_wire::detail::read_u16(input, offset, schema)
			|| offset + 4 > input.size()) return false;
		response.code = static_cast<RecoveryResultCode>(input[offset++]);
		response.disposition =
			static_cast<RecoveryDisposition>(input[offset++]);
		response.resync_scope =
			static_cast<RecoveryResyncScope>(input[offset++]);
		const std::uint8_t flags = input[offset++];
		if (!skill_event_wire::detail::read_u16(input, offset, reserved)
			|| !skill_event_wire::detail::read_u64(input, offset, request_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, response.identity.session_id)
			|| !skill_event_wire::detail::read_u64(input, offset, character_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, world_instance_id)
			|| !skill_event_wire::detail::read_u64(
				input, offset, response.server_sequence)
			|| !skill_event_wire::detail::read_u64(
				input, offset, response.server_runtime_revision)
			|| !skill_event_wire::detail::read_u64(
				input, offset, server_timestamp)
			|| !skill_event_wire::detail::read_u64(
				input, offset, response.barrier_id)
			|| schema != SchemaVersion || flags != 0 || reserved != 0)
			return false;
		response.request_id = RequestId{request_id};
		response.identity.character_id = CharacterId{character_id};
		response.identity.world_instance_id = WorldInstanceId{world_instance_id};
		response.server_timestamp_ms = static_cast<TimestampMs>(server_timestamp);
		std::vector<std::uint8_t> canonical;
		return offset == input.size()
			&& detail::recovery_response_is_valid(response)
			&& EncodeRecoveryResponse(response, canonical)
			&& std::equal(canonical.begin(), canonical.end(), input.begin());
	}
}
