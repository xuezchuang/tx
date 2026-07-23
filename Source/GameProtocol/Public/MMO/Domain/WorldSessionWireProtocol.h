#pragma once

#include "CommonTypes.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace mmo::world_session_wire
{
	inline constexpr std::uint16_t CommandWorldSessionDescriptor = 3022;
	inline constexpr std::uint16_t SchemaVersion = 1;
	inline constexpr std::size_t DescriptorBytes = 64;

	struct WorldSessionDescriptor
	{
		AccountId account_id{};
		CharacterId character_id{};
		EntityId entity_id{};
		WorldInstanceId world_instance_id{};
		std::uint32_t server_id{};
		std::uint32_t map_id{};
		std::int32_t layer{};
		std::uint16_t line_id{};
		TimestampMs issued_at_ms{};

		[[nodiscard]] bool isValid() const noexcept
		{
			return account_id.isValid() && character_id.isValid()
				&& entity_id.isValid() && world_instance_id.isValid()
				&& server_id != 0 && map_id != 0 && layer != 0
				&& issued_at_ms > 0;
		}
	};

	namespace detail
	{
		inline void append_u16(std::vector<std::uint8_t>& output,
			const std::uint16_t value)
		{
			output.push_back(static_cast<std::uint8_t>(value));
			output.push_back(static_cast<std::uint8_t>(value >> 8U));
		}

		inline void append_u32(std::vector<std::uint8_t>& output,
			const std::uint32_t value)
		{
			for (unsigned shift = 0; shift < 32; shift += 8)
				output.push_back(static_cast<std::uint8_t>(value >> shift));
		}

		inline void append_u64(std::vector<std::uint8_t>& output,
			const std::uint64_t value)
		{
			for (unsigned shift = 0; shift < 64; shift += 8)
				output.push_back(static_cast<std::uint8_t>(value >> shift));
		}

		inline bool read_u16(const std::span<const std::uint8_t> input,
			std::size_t& offset, std::uint16_t& value)
		{
			if (offset > input.size() || input.size() - offset < 2) return false;
			value = static_cast<std::uint16_t>(input[offset])
				| static_cast<std::uint16_t>(input[offset + 1]) << 8U;
			offset += 2;
			return true;
		}

		inline bool read_u32(const std::span<const std::uint8_t> input,
			std::size_t& offset, std::uint32_t& value)
		{
			if (offset > input.size() || input.size() - offset < 4) return false;
			value = 0;
			for (unsigned shift = 0; shift < 32; shift += 8)
				value |= static_cast<std::uint32_t>(input[offset++]) << shift;
			return true;
		}

		inline bool read_u64(const std::span<const std::uint8_t> input,
			std::size_t& offset, std::uint64_t& value)
		{
			if (offset > input.size() || input.size() - offset < 8) return false;
			value = 0;
			for (unsigned shift = 0; shift < 64; shift += 8)
				value |= static_cast<std::uint64_t>(input[offset++]) << shift;
			return true;
		}
	}

	[[nodiscard]] inline bool EncodeWorldSessionDescriptor(
		const WorldSessionDescriptor& descriptor,
		std::vector<std::uint8_t>& output)
	{
		output.clear();
		if (!descriptor.isValid()) return false;
		output.reserve(DescriptorBytes);
		detail::append_u16(output, SchemaVersion);
		detail::append_u16(output, 0);
		detail::append_u32(output, 0);
		detail::append_u64(output, descriptor.account_id.value);
		detail::append_u64(output, descriptor.character_id.value);
		detail::append_u64(output, descriptor.entity_id.value);
		detail::append_u64(output, descriptor.world_instance_id.value);
		detail::append_u32(output, descriptor.server_id);
		detail::append_u32(output, descriptor.map_id);
		detail::append_u32(output, std::bit_cast<std::uint32_t>(descriptor.layer));
		detail::append_u16(output, descriptor.line_id);
		detail::append_u16(output, 0);
		detail::append_u64(output,
			static_cast<std::uint64_t>(descriptor.issued_at_ms));
		return output.size() == DescriptorBytes;
	}

	[[nodiscard]] inline bool DecodeWorldSessionDescriptor(
		const std::span<const std::uint8_t> input,
		WorldSessionDescriptor& descriptor)
	{
		descriptor = {};
		if (input.size() != DescriptorBytes) return false;
		std::size_t offset = 0;
		std::uint16_t schema = 0;
		std::uint16_t flags = 0;
		std::uint16_t reserved16 = 0;
		std::uint32_t reserved32 = 0;
		std::uint32_t layer_bits = 0;
		std::uint64_t account_id = 0;
		std::uint64_t character_id = 0;
		std::uint64_t entity_id = 0;
		std::uint64_t world_instance_id = 0;
		std::uint64_t issued_at_ms = 0;
		if (!detail::read_u16(input, offset, schema)
			|| !detail::read_u16(input, offset, flags)
			|| !detail::read_u32(input, offset, reserved32)
			|| !detail::read_u64(input, offset, account_id)
			|| !detail::read_u64(input, offset, character_id)
			|| !detail::read_u64(input, offset, entity_id)
			|| !detail::read_u64(input, offset, world_instance_id)
			|| !detail::read_u32(input, offset, descriptor.server_id)
			|| !detail::read_u32(input, offset, descriptor.map_id)
			|| !detail::read_u32(input, offset, layer_bits)
			|| !detail::read_u16(input, offset, descriptor.line_id)
			|| !detail::read_u16(input, offset, reserved16)
			|| !detail::read_u64(input, offset, issued_at_ms)
			|| schema != SchemaVersion || flags != 0
			|| reserved32 != 0 || reserved16 != 0
			|| issued_at_ms > static_cast<std::uint64_t>(
				std::numeric_limits<TimestampMs>::max())) return false;
		descriptor.account_id = AccountId{account_id};
		descriptor.character_id = CharacterId{character_id};
		descriptor.entity_id = EntityId{entity_id};
		descriptor.world_instance_id = WorldInstanceId{world_instance_id};
		descriptor.layer = std::bit_cast<std::int32_t>(layer_bits);
		descriptor.issued_at_ms = static_cast<TimestampMs>(issued_at_ms);
		std::vector<std::uint8_t> canonical;
		return offset == input.size() && descriptor.isValid()
			&& EncodeWorldSessionDescriptor(descriptor, canonical)
			&& std::equal(canonical.begin(), canonical.end(), input.begin());
	}
}
