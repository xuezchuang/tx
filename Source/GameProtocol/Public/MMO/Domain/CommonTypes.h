#pragma once

// Canonical MMO domain types.
//
// These records are deliberately independent from Unreal Engine and from the
// legacy #pragma pack(1) network packets. They are not a raw-memory wire ABI:
// adapters must serialize fields explicitly so schema evolution remains safe.
// Every std::string value that crosses a wire or persistence boundary is valid
// UTF-8, including identifiers/message keys as well as player-visible text.
// Adapters must transcode platform-native strings and reject invalid UTF-8.

#include <compare>
#include <cstdint>
#include <string>
#include <vector>

namespace mmo
{
	inline constexpr std::uint32_t DomainSchemaVersion = 1;
	// Version of this transport-independent domain message schema. This is not
	// the legacy server build/version value (for example, 20180408).
	inline constexpr std::uint32_t DomainProtocolSchemaVersion = 1;

	template <typename Tag, typename Rep>
	struct StrongId
	{
		Rep value{};

		[[nodiscard]] constexpr bool isValid() const noexcept { return value != 0; }
		constexpr explicit operator bool() const noexcept { return isValid(); }

		friend constexpr bool operator==(const StrongId&, const StrongId&) = default;
		friend constexpr auto operator<=>(const StrongId&, const StrongId&) = default;
	};

	struct AccountIdTag;
	struct CharacterIdTag;
	struct EntityIdTag;
	struct ItemInstanceIdTag;
	struct EffectInstanceIdTag;
	struct CastIdTag;
	struct RequestIdTag;
	struct SessionIdTag;
	struct PartyIdTag;
	struct GuildIdTag;
	struct WorldInstanceIdTag;

	struct ClassIdTag;
	struct RaceIdTag;
	struct FactionIdTag;
	struct SkillIdTag;
	struct ItemIdTag;
	struct QuestIdTag;
	struct MonsterIdTag;
	struct NpcIdTag;
	struct StatusEffectIdTag;
	struct LootTableIdTag;
	struct CurrencyIdTag;
	struct MapIdTag;
	struct ZoneIdTag;
	struct SpawnIdTag;
	struct CooldownGroupIdTag;
	struct ShardIdTag;

	using AccountId = StrongId<AccountIdTag, std::uint64_t>;
	using CharacterId = StrongId<CharacterIdTag, std::uint64_t>;
	using EntityId = StrongId<EntityIdTag, std::uint64_t>;
	using ItemInstanceId = StrongId<ItemInstanceIdTag, std::uint64_t>;
	using EffectInstanceId = StrongId<EffectInstanceIdTag, std::uint64_t>;
	using CastId = StrongId<CastIdTag, std::uint64_t>;
	using RequestId = StrongId<RequestIdTag, std::uint64_t>;
	using SessionId = StrongId<SessionIdTag, std::uint64_t>;
	using PartyId = StrongId<PartyIdTag, std::uint64_t>;
	using GuildId = StrongId<GuildIdTag, std::uint64_t>;
	using WorldInstanceId = StrongId<WorldInstanceIdTag, std::uint64_t>;

	using ClassId = StrongId<ClassIdTag, std::uint32_t>;
	using RaceId = StrongId<RaceIdTag, std::uint32_t>;
	using FactionId = StrongId<FactionIdTag, std::uint32_t>;
	using SkillId = StrongId<SkillIdTag, std::uint32_t>;
	using ItemId = StrongId<ItemIdTag, std::uint32_t>;
	using QuestId = StrongId<QuestIdTag, std::uint32_t>;
	using MonsterId = StrongId<MonsterIdTag, std::uint32_t>;
	using NpcId = StrongId<NpcIdTag, std::uint32_t>;
	using StatusEffectId = StrongId<StatusEffectIdTag, std::uint32_t>;
	using LootTableId = StrongId<LootTableIdTag, std::uint32_t>;
	using CurrencyId = StrongId<CurrencyIdTag, std::uint32_t>;
	using MapId = StrongId<MapIdTag, std::uint32_t>;
	using ZoneId = StrongId<ZoneIdTag, std::uint32_t>;
	using SpawnId = StrongId<SpawnIdTag, std::uint32_t>;
	using CooldownGroupId = StrongId<CooldownGroupIdTag, std::uint32_t>;
	using ShardId = StrongId<ShardIdTag, std::uint32_t>;

	// Milliseconds since the Unix epoch in UTC. Persisted and wire-visible
	// instants use this type; zero means "not set" unless a field says otherwise.
	using TimestampMs = std::int64_t;

	// Elapsed milliseconds calculated from a monotonic clock. This is a duration,
	// not a clock reading or UTC instant; it has no process-specific epoch.
	using MonotonicDurationMs = std::uint64_t;

	enum class EntityKind : std::uint8_t
	{
		Unknown = 0,
		Player = 1,
		Monster = 2,
		Npc = 3,
		Pet = 4,
		Summon = 5,
		WorldObject = 6,
		Projectile = 7
	};

	enum class Gender : std::uint8_t
	{
		Unspecified = 0,
		Male = 1,
		Female = 2,
		Custom = 3
	};

	enum class ResourceType : std::uint8_t
	{
		Health = 0,
		Mana = 1,
		Rage = 2,
		Energy = 3,
		Stamina = 4,
		Focus = 5,
		ComboPoints = 6,
		Chi = 7,
		Custom = 255
	};

	enum class AttributeType : std::uint16_t
	{
		Strength = 0,
		Agility = 1,
		Stamina = 2,
		Intellect = 3,
		Spirit = 4,
		MaxHealth = 10,
		MaxMana = 11,
		MaxRage = 12,
		MaxEnergy = 13,
		MaxStamina = 14,
		PhysicalAttack = 20,
		SpellPower = 21,
		HealingPower = 22,
		Armor = 23,
		MagicResistance = 24,
		HitRating = 30,
		CriticalRating = 31,
		HasteRating = 32,
		ExpertiseRating = 33,
		ArmorPenetration = 34,
		SpellPenetration = 35,
		DodgeRating = 40,
		ParryRating = 41,
		BlockRating = 42,
		Resilience = 43,
		Tenacity = 44,
		MoveSpeed = 50,
		AttackSpeed = 51,
		CastSpeed = 52,
		CooldownReduction = 53,
		LifeSteal = 54,
		HealthRegen = 60,
		ManaRegen = 61,
		StaminaRegen = 62
	};

	enum class ModifierOperation : std::uint8_t
	{
		AddFlat = 0,
		AddPercent = 1,
		Multiply = 2,
		Override = 3,
		ClampMin = 4,
		ClampMax = 5
	};

	enum class DamageType : std::uint8_t
	{
		Physical = 0,
		Arcane = 1,
		Fire = 2,
		Frost = 3,
		Nature = 4,
		Shadow = 5,
		Holy = 6,
		Poison = 7,
		Bleed = 8,
		TrueDamage = 9
	};

	enum class TargetKind : std::uint8_t
	{
		None = 0,
		Self = 1,
		Entity = 2,
		GroundPoint = 3,
		Direction = 4
	};

	enum class TargetRelation : std::uint8_t
	{
		Any = 0,
		Self = 1,
		Friendly = 2,
		Hostile = 3,
		Party = 4,
		Raid = 5,
		Guild = 6
	};

	struct SchemaMetadata
	{
		std::uint32_t schema_version{DomainSchemaVersion};
		std::uint64_t revision{};
		TimestampMs updated_at_ms{};
	};

	struct Vector3
	{
		double x{};
		double y{};
		double z{};
	};

	struct Rotation
	{
		double pitch{};
		double yaw{};
		double roll{};
	};

	struct Transform
	{
		// Position uses centimeters and rotation uses degrees.
		Vector3 position_centimeters{};
		Rotation rotation{};
	};

	struct WorldPosition
	{
		MapId map_id{};
		ZoneId zone_id{};
		WorldInstanceId instance_id{};
		ShardId shard_id{};
		std::uint16_t line_id{};
		Transform transform{};
	};

	struct EntityRef
	{
		EntityId id{};
		EntityKind kind{EntityKind::Unknown};
	};

	struct TargetSpec
	{
		TargetKind kind{TargetKind::None};
		EntityRef entity{};
		Vector3 position_centimeters{};
		Vector3 direction{};
	};

	struct AttributeValue
	{
		AttributeType type{AttributeType::Strength};
		double base_value{};
		double flat_bonus{};
		double percent_bonus{};
		double final_value{};
	};

	struct AttributeSet
	{
		std::vector<AttributeValue> values{};
	};

	struct ResourcePool
	{
		ResourceType type{ResourceType::Health};
		double current{};
		double maximum{};
		double regeneration_per_second{};
	};

	struct StatModifier
	{
		EffectInstanceId instance_id{};
		EntityRef source{};
		AttributeType attribute{AttributeType::Strength};
		ModifierOperation operation{ModifierOperation::AddFlat};
		double value{};
		std::uint16_t stack_count{1};
		TimestampMs starts_at_ms{};
		TimestampMs expires_at_ms{};
	};
}
