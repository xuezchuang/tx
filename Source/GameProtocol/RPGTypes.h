#pragma once

#include "CoreMinimal.h"
#include "RPGTypes.generated.h"

UENUM(BlueprintType)
enum class ECombatFaction : uint8
{
	Neutral,
	Player,
	Monster,
	NPC
};

UENUM(BlueprintType)
enum class ESkillTargetType : uint8
{
	Self,
	Enemy,
	Ally,
	Ground
};

UENUM(BlueprintType)
enum class ESkillRangeType : uint8
{
	Melee,
	Ranged,
	Area
};

UENUM(BlueprintType)
enum class EQuestType : uint8
{
	KillMonster,
	CollectItem,
	TalkToNPC,
	EnterDungeon
};

UENUM(BlueprintType)
enum class EQuestState : uint8
{
	NotAccepted,
	Accepted,
	ReadyToTurnIn,
	Completed
};

UENUM(BlueprintType)
enum class EItemType : uint8
{
	Consumable,
	Equipment,
	Quest,
	Material
};

UENUM(BlueprintType)
enum class EEquipmentSlot : uint8
{
	Weapon,
	Head,
	Chest,
	Hands,
	Legs,
	Feet,
	Accessory
};

UENUM(BlueprintType)
enum class EMonsterAIState : uint8
{
	Idle,
	Patrol,
	Chase,
	Attack,
	Dead,
	Respawn
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FAttributeSnapshot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Experience = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ExperienceToNextLevel = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CurrentHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxMana = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CurrentMana = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Attack = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Defense = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MoveSpeed = 500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxStamina = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CurrentStamina = 100.0f;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FSkillConfigRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString SkillId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString IconTexturePath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ManaCost = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float StaminaCost = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Cooldown = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SkillPower = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Range = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Radius = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ESkillTargetType TargetType = ESkillTargetType::Enemy;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ESkillRangeType RangeType = ESkillRangeType::Melee;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMonsterConfigRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString MonsterId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxHealth = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MaxMana = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Attack = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Defense = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MoveSpeed = 350.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AttackRange = 160.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ChaseRange = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AttackCooldown = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float RespawnDelay = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 ExpReward = 25;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DropItemId;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FQuestObjectiveData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString MonsterId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString NpcId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 RequiredCount = 1;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FQuestRewardData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Experience = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> ItemIds;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<int32> ItemCounts;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FQuestConfigRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQuestType QuestType = EQuestType::KillMonster;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQuestObjectiveData Objective;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FQuestRewardData Reward;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FItemConfigRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EItemType ItemType = EItemType::Consumable;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 MaxStack = 99;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float HealAmount = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ManaAmount = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString EquipmentId;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FEquipmentConfigRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString EquipmentId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EEquipmentSlot Slot = EEquipmentSlot::Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float HealthBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ManaBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float AttackBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float DefenseBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MoveSpeedBonus = 0.0f;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FInventoryItemStack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Count = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FEquipmentSlotSave
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EEquipmentSlot Slot = EEquipmentSlot::Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ItemId;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FQuestProgressSave
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString QuestId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EQuestState State = EQuestState::NotAccepted;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 CurrentCount = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FPlayerSaveData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FAttributeSnapshot Attributes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FInventoryItemStack> InventoryItems;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FEquipmentSlotSave> EquippedItems;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FQuestProgressSave> QuestProgress;
};
