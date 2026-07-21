#pragma once

#include "CoreMinimal.h"
#include "MMOClientTypes.generated.h"

UENUM(BlueprintType)
enum class EMMOClientItemKind : uint8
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

UENUM(BlueprintType)
enum class EMMOClientItemBindingState : uint8
{
	Unbound = 0,
	BoundToCharacter = 1,
	BoundToAccount = 2
};

UENUM(BlueprintType)
enum class EMMOClientEquipmentSlot : uint8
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

UENUM(BlueprintType)
enum class EMMOClientInventoryContainerKind : uint8
{
	Backpack = 0,
	EquippedBag = 1,
	CharacterBank = 2
};

UENUM(BlueprintType)
enum class EMMOClientAttributeType : uint8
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

UENUM(BlueprintType)
enum class EMMOClientModifierOperation : uint8
{
	AddFlat = 0,
	AddPercent = 1,
	Multiply = 2,
	Override = 3,
	ClampMin = 4,
	ClampMax = 5
};

UENUM(BlueprintType)
enum class EMMOClientSocketColor : uint8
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

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientItemModifier
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	EMMOClientAttributeType Attribute = EMMOClientAttributeType::Strength;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	EMMOClientModifierOperation Operation = EMMOClientModifierOperation::AddFlat;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	double Value = 0.0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientItemAffix
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 AffixId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int32 Tier = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	TArray<FMMOClientItemModifier> RolledModifiers;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientItemSocket
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int32 Index = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	EMMOClientSocketColor Color = EMMOClientSocketColor::None;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	bool bUnlocked = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 InsertedGemInstanceId = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientEmbeddedGemStack
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	EMMOClientSocketColor Color = EMMOClientSocketColor::None;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int32 Count = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientItemInstance
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 DefinitionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 OwnerAccountId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 OwnerCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	EMMOClientItemBindingState BindingState = EMMOClientItemBindingState::Unbound;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 BoundAccountId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 BoundCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int32 CurrentDurability = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int32 MaximumDurability = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	TArray<FMMOClientItemModifier> RolledModifiers;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	TArray<FMMOClientItemAffix> Affixes;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	TArray<FMMOClientItemSocket> Sockets;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	TArray<FMMOClientEmbeddedGemStack> EmbeddedGems;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	FString CraftedByName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 ExpiresAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientInventorySlot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int32 SlotIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int64 ItemDefinitionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int32 Quantity = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientInventoryContainer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int64 ContainerId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	EMMOClientInventoryContainerKind Kind = EMMOClientInventoryContainerKind::Backpack;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int64 BackingItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int32 Capacity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	TArray<FMMOClientInventorySlot> Slots;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientEquippedItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Equipment")
	EMMOClientEquipmentSlot Slot = EMMOClientEquipmentSlot::None;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Equipment")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Equipment")
	int64 ItemDefinitionId = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientCharacterSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Character")
	int64 AccountId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Character")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Character")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Character")
	FString CharacterName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Character")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Character")
	int64 Experience = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Wallet")
	int64 Gold = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Wallet")
	int64 Diamonds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Character")
	int64 CharacterRevision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	int64 ItemRegistryRevision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	int64 InventoryRevision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Equipment")
	int64 EquipmentRevision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientCharacterStateView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Character")
	FMMOClientCharacterSummary Character;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Item")
	TArray<FMMOClientItemInstance> ItemInstances;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Inventory")
	TArray<FMMOClientInventoryContainer> InventoryContainers;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Equipment")
	TArray<FMMOClientEquippedItem> EquippedItems;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientLearnedSkill
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 LearnedAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientSkillCooldown
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CooldownGroupId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 AvailableCharges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 MaximumCharges = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 ReadyAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 NextChargeAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientSkillBook
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CasterEntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CooldownRevision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 GlobalCooldownReadyAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CatalogFingerprint = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 ServerTimestampMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 RemainingSkillEnergy = -1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	TArray<FMMOClientLearnedSkill> LearnedSkills;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	TArray<FMMOClientSkillCooldown> Cooldowns;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientActionBarSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|Skill")
	int32 SlotIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|Skill")
	int64 SkillId = 0;
};

UENUM(BlueprintType)
enum class EMMOClientQuestStatus : uint8
{
	Unavailable = 0,
	Available = 1,
	Active = 2,
	ReadyToTurnIn = 3,
	Completed = 4,
	Failed = 5,
	Abandoned = 6,
	Expired = 7
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientQuestObjectiveProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int32 ObjectiveId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int32 CurrentCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int32 RequiredCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	bool bCompleted = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 CompletedAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientQuestState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 QuestId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	EMMOClientQuestStatus Status = EMMOClientQuestStatus::Unavailable;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 AcceptedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 ExpiresAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 ReadyToTurnInAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	TArray<FMMOClientQuestObjectiveProgress> Objectives;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientQuestCompletion
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 QuestId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int32 CompletionCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 FirstCompletedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 LastCompletedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 NextAvailableAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientQuestJournal
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	TArray<FMMOClientQuestState> ActiveQuests;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Quest")
	TArray<FMMOClientQuestCompletion> CompletionHistory;
};

UENUM(BlueprintType)
enum class EMMOClientEntityKind : uint8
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

UENUM(BlueprintType)
enum class EMMOClientResourceType : uint8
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

UENUM(BlueprintType)
enum class EMMOClientDamageType : uint8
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

UENUM(BlueprintType)
enum class EMMOClientHitOutcome : uint8
{
	Uninitialized = 0,
	Hit = 1,
	Critical = 2,
	Miss = 3,
	Dodge = 4,
	Parry = 5,
	Block = 6,
	Resist = 7,
	Immune = 8,
	Absorb = 9,
	Evade = 10
};

UENUM(BlueprintType)
enum class EMMOClientMonsterLifeState : uint8
{
	Inactive = 0,
	Spawning = 1,
	Alive = 2,
	Dead = 3,
	Despawning = 4
};

UENUM(BlueprintType)
enum class EMMOClientStatusEffectLifecycle : uint8
{
	Inactive = 0,
	Active = 1,
	Expired = 2,
	Removed = 3
};

UENUM(BlueprintType)
enum class EMMOClientStatusEffectRemovalReason : uint8
{
	Expired = 0,
	Dispelled = 1,
	Consumed = 2,
	Replaced = 3,
	Death = 4,
	SourceRemoved = 5,
	Scripted = 6
};

UENUM(BlueprintType)
enum class EMMOClientTargetKind : uint8
{
	None = 0,
	Self = 1,
	Entity = 2,
	GroundPoint = 3,
	Direction = 4
};

UENUM(BlueprintType)
enum class EMMOClientTargetDisposition : uint8
{
	Unknown = 0,
	Friendly = 1,
	Hostile = 2,
	Neutral = 3,
	Dead = 4
};

UENUM(BlueprintType)
enum class EMMOClientSkillCastPhase : uint8
{
	Uninitialized = 0,
	Requested = 1,
	Casting = 2,
	Channeling = 3,
	Completed = 4,
	Interrupted = 5,
	Cancelled = 6,
	Rejected = 7
};

UENUM(BlueprintType)
enum class EMMOClientSkillCastFailureReason : uint8
{
	Uninitialized = 0,
	None = 1,
	UnknownSkill = 2,
	NotLearned = 3,
	CasterDead = 4,
	CasterControlled = 5,
	InvalidTarget = 6,
	WrongTargetRelation = 7,
	TargetOutOfRange = 8,
	TargetNotVisible = 9,
	InsufficientResource = 10,
	OnCooldown = 11,
	GlobalCooldown = 12,
	PrerequisiteNotMet = 13,
	Interrupted = 14,
	Cancelled = 15,
	ServerBusy = 16,
	SessionUnavailable = 17,
	DataNotConfirmed = 18
};

UENUM(BlueprintType)
enum class EMMOClientCombatEventKind : uint8
{
	Damage = 0,
	Healing = 1,
	StatusApplied = 2,
	StatusRemoved = 3,
	ThreatChanged = 4,
	SkillCast = 5
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientEntityRef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|World")
	int64 EntityId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|World")
	EMMOClientEntityKind Kind = EMMOClientEntityKind::Unknown;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientTargetSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|Target")
	EMMOClientTargetKind Kind = EMMOClientTargetKind::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|Target")
	FMMOClientEntityRef Entity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|Target")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|Target")
	FVector Direction = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientTargetSelection
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Target")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Target")
	FMMOClientEntityRef Entity;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Target")
	EMMOClientTargetDisposition Disposition = EMMOClientTargetDisposition::Unknown;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Target")
	FVector LastKnownLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Target")
	float Distance = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Target")
	int64 SelectedAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientSkillCastIntent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|Skill")
	int64 SkillId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MMO|Skill")
	FMMOClientTargetSpec Target;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientSkillCastState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 EventSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CastId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 RequestId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	FMMOClientEntityRef Caster;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 SkillLevel = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	FMMOClientTargetSpec Target;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	EMMOClientSkillCastPhase Phase = EMMOClientSkillCastPhase::Uninitialized;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	EMMOClientSkillCastFailureReason EndReason = EMMOClientSkillCastFailureReason::Uninitialized;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 StartedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CompletesAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 NextChannelTickAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 OccurredAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientAttributeValue
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	EMMOClientAttributeType Attribute = EMMOClientAttributeType::Strength;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	double BaseValue = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	double FlatBonus = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	double PercentBonus = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	double FinalValue = 0.0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientResourcePool
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	EMMOClientResourceType Type = EMMOClientResourceType::Health;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	double Current = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	double Maximum = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Attributes")
	double RegenerationPerSecond = 0.0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMonsterInstance
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	int64 DefinitionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	int64 SpawnId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	EMMOClientMonsterLifeState LifeState = EMMOClientMonsterLifeState::Inactive;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	TArray<FMMOClientAttributeValue> Attributes;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	TArray<FMMOClientResourcePool> Resources;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	FMMOClientEntityRef CurrentTarget;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	int64 SpawnedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	int64 DiedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Monster")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientDamageEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 EventSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 CastId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Target;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	EMMOClientDamageType DamageType = EMMOClientDamageType::Physical;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	EMMOClientHitOutcome HitOutcome = EMMOClientHitOutcome::Uninitialized;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double AttemptedAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double MitigatedAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double AbsorbedAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double BlockedAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double EffectiveAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double TargetHealthAfter = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	bool bLethal = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 OccurredAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientHealingEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 EventSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 CastId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Target;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double AttemptedAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double EffectiveAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double OverhealAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double TargetHealthAfter = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	bool bCritical = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 OccurredAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientStatusEffect
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 InstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 EffectId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Target;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int32 StackCount = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	EMMOClientStatusEffectLifecycle Lifecycle = EMMOClientStatusEffectLifecycle::Inactive;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 AppliedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 ExpiresAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 NextTickAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientThreatEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double Threat = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 UpdatedAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientThreatTable
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Owner;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef CurrentTarget;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	TArray<FMMOClientThreatEntry> Entries;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientCombatFeedEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	EMMOClientCombatEventKind Kind = EMMOClientCombatEventKind::Damage;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 EventSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Target;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 DefinitionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double EffectiveAmount = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	bool bCriticalOrLethal = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 OccurredAtMs = 0;
};

UENUM(BlueprintType)
enum class EMMOClientLootOwnership : uint8
{
	Public = 0,
	Personal = 1,
	Party = 2,
	RoundRobin = 3,
	MasterLoot = 4
};

UENUM(BlueprintType)
enum class EMMOClientLootEntryState : uint8
{
	Available = 0,
	Claimed = 1,
	Reserved = 2,
	Expired = 3
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientNpcInstance
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|NPC")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|NPC")
	int64 DefinitionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|World")
	int64 MapId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|World")
	int64 ZoneId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|World")
	int64 WorldInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|World")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|World")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|NPC")
	bool bInteractionEnabled = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|NPC")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientLootItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int32 EntryInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 ItemId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	EMMOClientLootEntryState State = EMMOClientLootEntryState::Available;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 ReservedForCharacterId = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientLootCurrency
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int32 EntryInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 CurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 Amount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	EMMOClientLootEntryState State = EMMOClientLootEntryState::Available;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 ReservedForCharacterId = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientLootInstance
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 LootInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 LootTableId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	FMMOClientEntityRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	EMMOClientLootOwnership Ownership = EMMOClientLootOwnership::Personal;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	TArray<int64> EligibleCharacterIds;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	TArray<FMMOClientLootItem> Items;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	TArray<FMMOClientLootCurrency> Currencies;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 ExpiresAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Loot")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientShopOfferState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 OfferId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int32 RemainingStock = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 NextRestockAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientShopState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 ShopId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	TArray<FMMOClientShopOfferState> Offers;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientShopPurchaseLedgerEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 ShopId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 OfferId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int32 PurchasedQuantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 WindowStartedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 NextResetAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientShopPurchaseLedger
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Shop")
	TArray<FMMOClientShopPurchaseLedgerEntry> Entries;
};

UENUM(BlueprintType)
enum class EMMOClientQuestMutationAction : uint8
{
	Accept = 0,
	TurnIn = 1,
	Abandon = 2
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientNpcInteractionIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 NpcEntityId = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientOpenLootIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 LootInstanceId = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientClaimLootIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 LootInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	TArray<int32> EntryInstanceIds;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientOpenShopIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 NpcEntityId = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientBuyShopOfferIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 NpcEntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ShopId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 OfferId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int32 Quantity = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientSellItemIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 NpcEntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int32 Quantity = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientQuestMutationIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 QuestId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	EMMOClientQuestMutationAction Action = EMMOClientQuestMutationAction::Accept;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 NpcEntityId = 0;
};
