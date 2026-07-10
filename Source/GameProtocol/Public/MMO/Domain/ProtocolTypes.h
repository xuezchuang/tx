#pragma once

#include "CommonTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mmo
{
	enum class MessageClass : std::uint8_t
	{
		Command = 0,
		Response = 1,
		Event = 2,
		Snapshot = 3,
		Heartbeat = 4
	};

	enum class ResultCode : std::uint16_t
	{
		Uninitialized = 0,
		Success = 1,
		InvalidRequest = 2,
		Unauthenticated = 3,
		Unauthorized = 4,
		NotFound = 5,
		InvalidState = 6,
		Conflict = 7,
		RateLimited = 8,
		ValidationFailed = 9,
		VersionMismatch = 10,
		OutOfRange = 20,
		InvalidTarget = 21,
		CooldownActive = 22,
		InsufficientResource = 23,
		InventoryFull = 24,
		ItemLocked = 25,
		QuestUnavailable = 26,
		InternalError = 500
	};

	enum class ResyncScope : std::uint8_t
	{
		Character = 0,
		Inventory = 1,
		Equipment = 2,
		Skills = 3,
		Quests = 4,
		World = 5,
		FullSession = 6
	};

	struct MessageHeader
	{
		std::uint32_t domain_protocol_schema_version{DomainProtocolSchemaVersion};
		std::uint32_t payload_schema_version{DomainSchemaVersion};
		std::uint32_t message_id{};
		MessageClass message_class{MessageClass::Command};
		SessionId session_id{};
		RequestId request_id{};
		std::uint64_t sequence{};
		TimestampMs sent_at_ms{};
	};

	struct OperationResult
	{
		RequestId request_id{};
		ResultCode code{ResultCode::Uninitialized};
		std::string reason_key{};
		std::uint64_t authoritative_revision{};

		[[nodiscard]] constexpr bool succeeded() const noexcept
		{
			return code == ResultCode::Success;
		}
	};

	struct ClientHello
	{
		std::string client_build{};
		std::string platform{};
		std::string locale{};
		std::string auth_ticket{};
		std::vector<std::uint32_t> supported_domain_protocol_schema_versions{};
	};

	struct ServerHello
	{
		OperationResult result{};
		SessionId session_id{};
		std::uint32_t negotiated_domain_protocol_schema_version{DomainProtocolSchemaVersion};
		std::string server_build{};
		TimestampMs server_time_ms{};
		std::uint32_t heartbeat_interval_ms{15000};
	};

	struct HeartbeatMessage
	{
		SessionId session_id{};
		std::uint64_t last_received_sequence{};
		TimestampMs sender_time_ms{};
	};

	struct SnapshotAcknowledgement
	{
		ResyncScope scope{ResyncScope::Character};
		std::uint64_t applied_revision{};
	};

	struct ResyncRequest
	{
		ResyncScope scope{ResyncScope::FullSession};
		std::uint64_t known_revision{};
	};
}
