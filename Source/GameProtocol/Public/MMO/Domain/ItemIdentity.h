#pragma once

// Server-authoritative item instance id generation.
//
// The id layout keeps the sign bit clear so legacy signed 64-bit persistence
// can store it unchanged:
//   [ logical microseconds since 2024-01-01 UTC | 10-bit server node id ]
// A process-local atomic logical clock makes concurrent calls unique and
// continues monotonically if the wall clock stalls or moves backwards.
// Deployments must assign a distinct node id to every concurrently running
// authoritative item-creating server.

#include "CommonTypes.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <limits>
#include <stdexcept>

namespace mmo
{
	inline constexpr std::uint8_t ItemInstanceIdNodeBits = 10;
	inline constexpr std::uint16_t ItemInstanceIdNodeMask =
		(1u << ItemInstanceIdNodeBits) - 1u;
	inline constexpr std::uint64_t ItemInstanceIdEpochUnixMicroseconds =
		1'704'067'200'000'000ull; // 2024-01-01T00:00:00Z

	class ItemInstanceIdGenerator
	{
	public:
		explicit ItemInstanceIdGenerator(std::uint16_t node_id) noexcept
			: node_id_(node_id & ItemInstanceIdNodeMask)
		{
		}

		[[nodiscard]] ItemInstanceId generate()
		{
			const auto now = std::chrono::duration_cast<std::chrono::microseconds>(
				std::chrono::system_clock::now().time_since_epoch()).count();
			return generateAtUnixMicroseconds(now > 0 ? static_cast<std::uint64_t>(now) : 0);
		}

		// Public for deterministic tests and controlled import/migration tools.
		[[nodiscard]] ItemInstanceId generateAtUnixMicroseconds(
			std::uint64_t unix_microseconds)
		{
			const std::uint64_t elapsed = unix_microseconds > ItemInstanceIdEpochUnixMicroseconds
				? unix_microseconds - ItemInstanceIdEpochUnixMicroseconds
				: 1;
			constexpr std::uint64_t MaxLogicalMicroseconds =
				static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) >>
				ItemInstanceIdNodeBits;
			if (elapsed > MaxLogicalMicroseconds)
			{
				throw std::overflow_error("item instance id timestamp exceeds the supported range");
			}

			std::uint64_t observed = last_logical_microseconds_.load(std::memory_order_relaxed);
			for (;;)
			{
				if (observed == MaxLogicalMicroseconds)
				{
					throw std::overflow_error("item instance id logical clock is exhausted");
				}

				const std::uint64_t candidate = std::max(elapsed, observed + 1);
				if (last_logical_microseconds_.compare_exchange_weak(
					observed,
					candidate,
					std::memory_order_relaxed,
					std::memory_order_relaxed))
				{
					return ItemInstanceId{
						(candidate << ItemInstanceIdNodeBits) | node_id_};
				}
			}
		}

	private:
		std::uint16_t node_id_{};
		std::atomic<std::uint64_t> last_logical_microseconds_{};
	};
}
