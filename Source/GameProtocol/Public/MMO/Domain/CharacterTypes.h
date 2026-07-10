#pragma once

#include "CommonTypes.h"

#include <cstdint>
#include <string>
#include <vector>

namespace mmo
{
	enum class CharacterPresenceState : std::uint8_t
	{
		Offline = 0,
		Loading = 1,
		Online = 2,
		Disconnected = 3
	};

	enum class AppearanceSlot : std::uint8_t
	{
		Body = 0,
		Face = 1,
		Hair = 2,
		HairColor = 3,
		SkinColor = 4,
		EyeColor = 5,
		Marking = 6,
		Voice = 7
	};

	// Static data used to validate character creation choices.
	struct AppearanceOptionDefinition
	{
		AppearanceSlot slot{AppearanceSlot::Body};
		std::uint32_t option_id{};
		std::string code{};
	};

	struct CharacterResourceDefinition
	{
		ResourceType type{ResourceType::Health};
		double starting_value{};
		double maximum_value{};
		double regeneration_per_second{};
	};

	struct CharacterDefinition
	{
		SchemaMetadata metadata{};
		RaceId race_id{};
		ClassId class_id{};
		FactionId faction_id{};
		std::uint16_t starting_level{1};
		WorldPosition starting_position{};
		AttributeSet base_attributes{};
		std::vector<CharacterResourceDefinition> resources{};
		std::vector<AppearanceOptionDefinition> appearance_options{};
	};

	// Persisted and runtime character state.
	struct CharacterIdentityState
	{
		AccountId account_id{};
		CharacterId character_id{};
		EntityId entity_id{};
		std::string name{};
		RaceId race_id{};
		ClassId class_id{};
		FactionId faction_id{};
		TimestampMs created_at_ms{};
	};

	struct AppearanceSelectionState
	{
		AppearanceSlot slot{AppearanceSlot::Body};
		std::uint32_t option_id{};
	};

	struct CharacterAppearanceState
	{
		Gender gender{Gender::Unspecified};
		std::uint32_t body_type_id{};
		std::vector<AppearanceSelectionState> selections{};
	};

	struct CharacterGrowthState
	{
		std::uint16_t level{1};
		std::uint64_t experience{};
		std::uint64_t experience_to_next_level{};
		std::uint64_t rested_experience{};
		std::uint32_t unspent_attribute_points{};
		std::uint32_t unspent_talent_points{};
	};

	struct CharacterPositionState
	{
		WorldPosition world_position{};
		Vector3 velocity_centimeters_per_second{};
		TimestampMs server_timestamp_ms{};
	};

	struct CharacterAttributeState
	{
		AttributeSet attributes{};
		std::vector<ResourcePool> resources{};
		TimestampMs recalculated_at_ms{};
	};

	struct FactionReputationState
	{
		FactionId faction_id{};
		std::int32_t value{};
		bool at_war{};
		bool inactive{};
		TimestampMs updated_at_ms{};
	};

	struct ReputationState
	{
		CharacterId character_id{};
		std::uint64_t revision{};
		std::vector<FactionReputationState> factions{};
	};

	struct CharacterState
	{
		CharacterIdentityState identity{};
		CharacterAppearanceState appearance{};
		CharacterGrowthState growth{};
		CharacterPositionState position{};
		CharacterAttributeState attributes{};
		CharacterPresenceState presence{CharacterPresenceState::Offline};
		std::uint64_t revision{};
	};
}
