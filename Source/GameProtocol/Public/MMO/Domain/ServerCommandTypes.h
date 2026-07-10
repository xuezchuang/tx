#pragma once

// Server-only command dispatch records. These types are not client payloads
// and must never be registered with a wire serializer.

#include "ProtocolTypes.h"

#include <cstdint>

namespace mmo
{
	struct CommandContext
	{
		// Constructed only after validating MessageHeader and authenticating the
		// session. The character is resolved from the authenticated session.
		SessionId session_id{};
		RequestId request_id{};
		CharacterId character_id{};
		std::uint64_t client_sequence{};
		TimestampMs client_time_ms{};
	};

	// Service-layer envelope produced after authentication. Transport adapters
	// deserialize only TPayload, then attach trusted context before dispatch.
	template <typename TPayload>
	struct AuthenticatedCommand
	{
		CommandContext context{};
		TPayload payload{};
	};
}
