#pragma once

// Canonical item, inventory, equipment, and currency domain records.
// These types are pure C++ data. Transport adapters must serialize fields
// explicitly and the authoritative server must validate every command.

#include "ProtocolTypes.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mmo
{
	struct ItemAffixIdTag;
	struct InventoryContainerIdTag;

	using ItemAffixId = StrongId<ItemAffixIdTag, std::uint32_t>;
	using InventoryContainerId = StrongId<InventoryContainerIdTag, std::uint64_t>;

	enum class ItemKind : std::uint8_t
	{
		Miscellaneous = 0,
		Consumable = 1,
		Material = 2,
		Quest = 3,
		Weapon = 4,
		Armor = 5,
		Accessory = 6,
		Container = 7,
		Gem = 8,
		Recipe = 9,
		Mount = 10,
		Pet = 11,
		CurrencyToken = 12
	};

	enum class ItemQuality : std::uint8_t
	{
		Poor = 0,
		Common = 1,
		Uncommon = 2,
		Rare = 3,
		Epic = 4,
		Legendary = 5,
		Artifact = 6,
		Heirloom = 7,
		Mythic = 8
	};

	enum class ItemBindingRule : std::uint8_t
	{
		None = 0,
		BindOnPickup = 1,
		BindOnEquip = 2,
		BindOnUse = 3,
		CharacterBound = 4,
		AccountBound = 5,
		QuestBound = 6
	};

	enum class ItemBindingState : std::uint8_t
	{
		Unbound = 0,
		BoundToCharacter = 1,
		BoundToAccount = 2
	};

	enum class WeaponType : std::uint8_t
	{
		None = 0,
		Sword = 1,
		Axe = 2,
		Mace = 3,
		Dagger = 4,
		Spear = 5,
		Polearm = 6,
		Staff = 7,
		Bow = 8,
		Crossbow = 9,
		Gun = 10,
		Wand = 11,
		Fist = 12,
		Thrown = 13
	};

	enum class WeaponHandedness : std::uint8_t
	{
		None = 0,
		OneHand = 1,
		TwoHand = 2,
		MainHandOnly = 3,
		OffHandOnly = 4,
		Ranged = 5
	};

	enum class ArmorType : std::uint8_t
	{
		None = 0,
		Cloth = 1,
		Leather = 2,
		Mail = 3,
		Plate = 4,
		Shield = 5
	};

	enum class EquipmentSlot : std::uint8_t
	{
		None = 0,
		Head = 1,
		Neck = 2,
		Shoulders = 3,
		Back = 4,
		Chest = 5,
		Shirt = 6,
		Tabard = 7,
		Wrists = 8,
		Hands = 9,
		Waist = 10,
		Legs = 11,
		Feet = 12,
		FingerLeft = 13,
		FingerRight = 14,
		TrinketLeft = 15,
		TrinketRight = 16,
		MainHand = 17,
		OffHand = 18,
		Ranged = 19
	};

	enum class SocketColor : std::uint8_t
	{
		None = 0,
		Red = 1,
		Blue = 2,
		Yellow = 3,
		Meta = 4,
		Prismatic = 5,
		Cogwheel = 6,
		Green = 7,
		Purple = 8
	};

	enum class CharacterInventoryContainerKind : std::uint8_t
	{
		Backpack = 0,
		EquippedBag = 1,
		CharacterBank = 2
	};

	enum class AccountInventoryContainerKind : std::uint8_t
	{
		AccountBank = 0
	};

	enum class TransientInventoryContainerKind : std::uint8_t
	{
		MailAttachment = 0,
		TradeWindow = 1,
		Temporary = 2
	};

	enum class ItemCommandResultCode : std::uint16_t
	{
		Uninitialized = 0,
		Success = 1,
		InvalidRequest = 2,
		CharacterNotFound = 3,
		ItemNotFound = 4,
		ContainerNotFound = 5,
		SlotOutOfRange = 6,
		SlotOccupied = 7,
		InventoryFull = 8,
		InvalidQuantity = 9,
		ItemsCannotStack = 10,
		RequirementNotMet = 11,
		InvalidEquipmentSlot = 12,
		ItemBroken = 13,
		ItemOnCooldown = 14,
		ItemCannotBeUsed = 15,
		ItemCannotBeDestroyed = 16,
		ItemCannotBeMoved = 17,
		InsufficientCurrency = 18,
		RepairUnavailable = 19,
		Conflict = 20,
		RateLimited = 21,
		InternalError = 255
	};

	// Static definitions.

	struct CurrencyAmountDefinition
	{
		CurrencyId currency_id{};
		std::int64_t amount{};
	};

	struct CurrencyDefinition
	{
		SchemaMetadata metadata{};
		CurrencyId id{};
		std::string name{};
		std::string description{};
		std::string icon_asset_key{};
		std::int64_t maximum_balance{};
		bool account_wide{};
		bool tradeable{};
	};

	struct ItemRequirementDefinition
	{
		std::uint32_t minimum_character_level{};
		std::uint32_t maximum_character_level{};
		std::uint32_t minimum_item_level{};
		std::vector<ClassId> allowed_classes{};
		std::vector<RaceId> allowed_races{};
		FactionId required_faction{};
		std::int32_t minimum_faction_reputation{};
		SkillId required_skill{};
		std::uint16_t required_skill_rank{};
		std::vector<QuestId> required_completed_quests{};
	};

	struct ItemModifierDefinition
	{
		AttributeType attribute{AttributeType::Strength};
		ModifierOperation operation{ModifierOperation::AddFlat};
		double value{};
	};

	struct ItemAffixDefinition
	{
		SchemaMetadata metadata{};
		ItemAffixId id{};
		std::string name{};
		std::uint16_t tier{};
		ItemQuality minimum_quality{ItemQuality::Common};
		std::vector<ItemKind> allowed_item_kinds{};
		std::vector<ItemModifierDefinition> modifiers{};
	};

	struct DurabilityDefinition
	{
		bool enabled{};
		std::uint32_t maximum{};
		// Fraction in [0, 1].
		double loss_fraction_on_death{};
		double loss_per_combat_event{};
	};

	struct SocketDefinition
	{
		std::uint8_t index{};
		SocketColor color{SocketColor::None};
		std::uint32_t unlock_item_level{};
	};

	struct WeaponDefinition
	{
		WeaponType type{WeaponType::None};
		WeaponHandedness handedness{WeaponHandedness::None};
		DamageType damage_type{DamageType::Physical};
		double minimum_damage{};
		double maximum_damage{};
		std::uint32_t attack_interval_ms{};
		double minimum_range_centimeters{};
		double maximum_range_centimeters{};
	};

	struct ArmorDefinition
	{
		ArmorType type{ArmorType::None};
		double armor_value{};
		double block_value{};
	};

	struct ContainerItemDefinition
	{
		std::uint16_t capacity{};
		std::vector<ItemKind> accepted_item_kinds{};
	};

	struct ItemDefinition
	{
		SchemaMetadata metadata{};
		ItemId id{};
		std::string name{};
		std::string description{};
		std::string icon_asset_key{};
		ItemKind kind{ItemKind::Miscellaneous};
		ItemQuality quality{ItemQuality::Common};
		ItemBindingRule binding_rule{ItemBindingRule::None};
		std::uint32_t item_level{};
		std::uint32_t maximum_stack_size{1};
		std::uint32_t unique_limit{};
		bool consumable{};
		bool tradeable{};
		bool sellable{};
		bool destroyable{true};
		ItemRequirementDefinition requirements{};
		std::vector<EquipmentSlot> allowed_equipment_slots{};
		std::vector<ItemModifierDefinition> base_modifiers{};
		std::vector<ItemAffixId> affix_pool{};
		std::uint8_t maximum_affix_count{};
		std::vector<SocketDefinition> sockets{};
		std::vector<ItemModifierDefinition> socket_bonus{};
		DurabilityDefinition durability{};
		WeaponDefinition weapon{};
		ArmorDefinition armor{};
		ContainerItemDefinition container{};
		std::vector<CurrencyAmountDefinition> vendor_buy_price{};
		std::vector<CurrencyAmountDefinition> vendor_sell_price{};
		SkillId use_skill_id{};
		std::uint32_t use_cooldown_ms{};
	};

	// Runtime instances and authoritative state.

	struct RolledItemModifierState
	{
		AttributeType attribute{AttributeType::Strength};
		ModifierOperation operation{ModifierOperation::AddFlat};
		double value{};
	};

	struct ItemAffixState
	{
		ItemAffixId affix_id{};
		std::uint16_t tier{};
		std::vector<RolledItemModifierState> rolled_modifiers{};
	};

	struct DurabilityState
	{
		std::uint32_t current{};
		std::uint32_t maximum{};
	};

	struct SocketState
	{
		std::uint8_t index{};
		SocketColor color{SocketColor::None};
		bool unlocked{};
		ItemInstanceId inserted_gem_instance_id{};
	};

	// Compatibility state for legacy inventories that persist socket contents
	// as color counts rather than independently owned gem item instances. New
	// systems should use SocketState + inserted_gem_instance_id instead.
	struct EmbeddedGemStackState
	{
		SocketColor color{SocketColor::None};
		std::uint16_t count{};
	};

	struct ItemInstance
	{
		ItemInstanceId instance_id{};
		ItemId definition_id{};
		AccountId owner_account_id{};
		CharacterId owner_character_id{};
		ItemBindingState binding_state{ItemBindingState::Unbound};
		AccountId bound_account_id{};
		CharacterId bound_character_id{};
		std::uint32_t quantity{};
		DurabilityState durability{};
		std::vector<RolledItemModifierState> rolled_modifiers{};
		std::vector<ItemAffixState> affixes{};
		std::vector<SocketState> sockets{};
		std::vector<EmbeddedGemStackState> embedded_gems{};
		std::string crafted_by_name{};
		TimestampMs created_at_ms{};
		TimestampMs expires_at_ms{};
		std::uint64_t revision{};
	};

	// The authoritative account registry is the only owner of ItemInstance
	// records. Every live ItemInstanceId occurs exactly once in the registry;
	// inventory, equipment, sockets, and container placements store IDs only.
	struct ItemInstanceRegistryState
	{
		AccountId account_id{};
		std::uint64_t revision{};
		std::vector<ItemInstance> instances{};
	};

	struct InventoryLocationState
	{
		InventoryContainerId container_id{};
		std::uint16_t slot_index{};
	};

	struct InventorySlotState
	{
		std::uint16_t slot_index{};
		ItemInstanceId item_instance_id{};
	};

	struct CharacterInventoryContainerState
	{
		InventoryContainerId container_id{};
		CharacterInventoryContainerKind kind{CharacterInventoryContainerKind::Backpack};
		ItemInstanceId backing_item_instance_id{};
		std::uint16_t capacity{};
		std::uint64_t revision{};
		std::vector<InventorySlotState> slots{};
	};

	struct CharacterInventoryState
	{
		CharacterId character_id{};
		std::uint64_t revision{};
		std::vector<CharacterInventoryContainerState> containers{};
	};

	struct AccountInventoryContainerState
	{
		InventoryContainerId container_id{};
		AccountInventoryContainerKind kind{AccountInventoryContainerKind::AccountBank};
		ItemInstanceId backing_item_instance_id{};
		std::uint16_t capacity{};
		std::uint64_t revision{};
		std::vector<InventorySlotState> slots{};
	};

	struct AccountInventoryState
	{
		AccountId account_id{};
		std::uint64_t revision{};
		std::vector<AccountInventoryContainerState> containers{};
	};

	// Mail, trade, and short-lived staging containers are runtime aggregates.
	// They have independent lifecycle/persistence and are never embedded in a
	// persisted account or character snapshot.
	struct TransientInventoryContainerState
	{
		InventoryContainerId container_id{};
		TransientInventoryContainerKind kind{TransientInventoryContainerKind::Temporary};
		ItemInstanceId backing_item_instance_id{};
		std::uint16_t capacity{};
		std::uint64_t revision{};
		std::vector<InventorySlotState> slots{};
	};

	struct TransientInventoryState
	{
		AccountId account_id{};
		CharacterId character_id{};
		SessionId session_id{};
		std::uint64_t revision{};
		std::vector<TransientInventoryContainerState> containers{};
	};

	struct EquippedItemState
	{
		EquipmentSlot slot{EquipmentSlot::None};
		ItemInstanceId item_instance_id{};
	};

	struct EquipmentState
	{
		CharacterId character_id{};
		std::uint64_t revision{};
		std::vector<EquippedItemState> equipped_items{};
	};

	struct CurrencyBalanceState
	{
		CurrencyId currency_id{};
		std::int64_t balance{};
	};

	struct CharacterWalletState
	{
		CharacterId character_id{};
		std::uint64_t revision{};
		std::vector<CurrencyBalanceState> balances{};
	};

	struct AccountWalletState
	{
		AccountId account_id{};
		std::uint64_t revision{};
		std::vector<CurrencyBalanceState> balances{};
	};

	// Client commands express intent only. They never provide prices, derived
	// attributes, binding decisions, durability outcomes, or final state.

	struct MoveItemCommand
	{
		ItemInstanceId item_instance_id{};
		InventoryContainerId destination_container_id{};
		std::uint16_t destination_slot_index{};
	};

	struct SplitItemStackCommand
	{
		ItemInstanceId source_item_instance_id{};
		std::uint32_t quantity{};
		InventoryContainerId destination_container_id{};
		std::uint16_t destination_slot_index{};
	};

	struct MergeItemStacksCommand
	{
		ItemInstanceId source_item_instance_id{};
		ItemInstanceId destination_item_instance_id{};
	};

	struct UseItemCommand
	{
		ItemInstanceId item_instance_id{};
		TargetSpec target{};
	};

	struct DestroyItemCommand
	{
		ItemInstanceId item_instance_id{};
		std::uint32_t quantity{};
	};

	struct EquipItemCommand
	{
		ItemInstanceId item_instance_id{};
		EquipmentSlot requested_slot{EquipmentSlot::None};
	};

	struct UnequipItemCommand
	{
		EquipmentSlot slot{EquipmentSlot::None};
		InventoryContainerId preferred_destination_container_id{};
	};

	struct RepairItemsCommand
	{
		NpcId repairer_npc_id{};
		bool repair_all{};
		std::vector<ItemInstanceId> item_instance_ids{};
	};

	// Snapshot members are engaged only when the server supplies an
	// authoritative replacement; failed commands leave them disengaged. An
	// engaged snapshot requires its matching revision field and the values must
	// agree.

	struct ItemMutationRevisions
	{
		std::optional<std::uint64_t> character_revision{};
		std::optional<std::uint64_t> item_registry_revision{};
		std::optional<std::uint64_t> character_inventory_revision{};
		std::optional<std::uint64_t> account_inventory_revision{};
		std::optional<std::uint64_t> transient_inventory_revision{};
		std::optional<std::uint64_t> equipment_revision{};
		std::optional<std::uint64_t> character_wallet_revision{};
		std::optional<std::uint64_t> account_wallet_revision{};
	};

	struct ItemCommandResult
	{
		RequestId request_id{};
		ItemCommandResultCode code{ItemCommandResultCode::Uninitialized};
		std::string message_key{};
		std::vector<ItemInstanceId> affected_item_instance_ids{};
		ItemMutationRevisions revisions{};
		std::optional<ItemInstanceRegistryState> item_registry{};
		std::optional<CharacterInventoryState> character_inventory{};
		std::optional<AccountInventoryState> account_inventory{};
		std::optional<TransientInventoryState> transient_inventory{};
		std::optional<EquipmentState> equipment{};
		std::optional<CharacterWalletState> character_wallet{};
		std::optional<AccountWalletState> account_wallet{};
	};
}
