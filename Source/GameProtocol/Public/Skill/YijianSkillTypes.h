#pragma once

#include "CoreMinimal.h"
#include "YijianSkillTypes.generated.h"

/**
 * Data-only skill definitions shared by presentation and client-side validation.
 * The server owns execution; these structures intentionally keep damage tuning
 * separate from cast/cooldown/status mechanics.
 */
USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FYijianSkillEffectConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString EffectId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString EffectType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Trigger;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Target;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString DamageType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double MinValue = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double MaxValue = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double Value = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double SecondaryValue = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double Percent = 0.0;

	// Proc probability only. StatusHitRating is a separate combat rating.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double ProcChance = 0.0;

	// False when the screenshot confirms a conditional proc but not its full formula;
	// authoritative execution must remain disabled until the rule becomes final.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool ProcChanceFinal = true;

	// Target levels at or below this value use ProcChance without falloff.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 FullChanceTargetLevelMax = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString AboveThresholdProcPolicy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString StatusId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 StatusLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 StatusHitRating = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 DurationMs = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 IntervalMs = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 TickCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaxTargets = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 DispelCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Notes;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FYijianSkillLevelConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SkillEnergyCost = 0;

	// Confirmed, Unknown, or NotApplicable. Active zero-cost values must never
	// be treated as confirmed unless this field explicitly says Confirmed.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString SkillEnergyCostEvidence = TEXT("Confirmed");

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 CastTimeMs = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 CooldownMs = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 GlobalCooldownMs = 0;

	// Source-game range units. The conversion scale lives on the catalog and
	// remains reference-only until RangeUnitScaleConfirmed is true.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double RangeUnits = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double RadiusUnits = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double PowerPercent = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool DamageValuesFinal = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FYijianSkillEffectConfig> Effects;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FYijianSkillCurrencyCostConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString CurrencyId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int64 Amount = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FYijianRequiredSkillConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int64 NumericSkillId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MinimumLevel = 1;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FYijianSkillLearningRuleConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 TargetLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 RequiredCharacterLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString RequiredRealmId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 SkillPointCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FYijianSkillCurrencyCostConfig> CurrencyCosts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FYijianRequiredSkillConfig> RequiredSkills;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<int64> RequiredQuestIds;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FYijianSkillDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int64 NumericSkillId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString SkillId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString SchoolId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString SchoolName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Order = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 LegacySkillIndex = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Category;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString TargetMode;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString TargetRelation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString RequiredWeaponTag;

	// Confirmed or Unknown. Empty RequiredWeaponTag plus Unknown does not mean
	// that the skill has no equipment requirement.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString RequiredWeaponEvidence = TEXT("Confirmed");

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString ExclusiveGroup;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString IconTexturePath;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 ReferenceLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool ReferenceLevelConfirmed = false;

	// Unknown or Confirmed. Confirmed rules must contain one canonical row for
	// every target level from 1 through MaximumLevel.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString LearningRulesEvidence = TEXT("Unknown");

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 MaximumLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FYijianSkillLearningRuleConfig> LearningRules;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString ImplementationState;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FYijianSkillLevelConfig> Levels;

	const FYijianSkillLevelConfig* FindLevel(int32 RequestedLevel) const
	{
		for (const FYijianSkillLevelConfig& LevelDefinition : Levels)
		{
			if (LevelDefinition.Level == RequestedLevel)
			{
				return &LevelDefinition;
			}
		}
		return nullptr;
	}

	const FYijianSkillLevelConfig* GetReferenceLevelDefinition() const
	{
		if (const FYijianSkillLevelConfig* Exact = FindLevel(ReferenceLevel))
		{
			return Exact;
		}
		return Levels.IsEmpty() ? nullptr : &Levels[0];
	}

	bool IsPassive() const { return Category.Equals(TEXT("Passive"), ESearchCase::IgnoreCase); }
	bool IsRuntimeFullyExecutable() const
	{
		return ImplementationState.Equals(TEXT("FullyExecutable"), ESearchCase::CaseSensitive);
	}
	bool IsLifecycleSample() const
	{
		return ImplementationState.Equals(TEXT("CoreLoop"), ESearchCase::CaseSensitive);
	}
};

USTRUCT()
struct GAMEPROTOCOL_API FYijianSkillCatalog
{
	GENERATED_BODY()

	UPROPERTY()
	int32 SchemaVersion = 0;

	UPROPERTY()
	FString Faction;

	UPROPERTY()
	double RangeUnitCentimeters = 0.0;

	UPROPERTY()
	bool RangeUnitScaleConfirmed = false;

	UPROPERTY()
	bool LearningRulesConfirmed = false;

	UPROPERTY()
	TArray<FYijianSkillDefinition> Skills;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FYijianStatusModifierConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Attribute;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Operation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double Value = 0.0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FYijianStatusDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int64 NumericStatusId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString StatusId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Category;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString DurationPolicy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString ExclusiveGroup;

	// Stable status ids that are allowed to coexist despite sharing ExclusiveGroup.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FString> ExclusiveGroupExceptions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FYijianStatusModifierConfig> Modifiers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FString> Immunities;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool RemovesOnDamage = false;

	// 0 when the status has no damage-removal rule; otherwise an exact [0, 1] chance.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	double RemoveOnDamageChance = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool DispelProtected = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString Notes;
};

USTRUCT()
struct GAMEPROTOCOL_API FYijianStatusCatalog
{
	GENERATED_BODY()

	UPROPERTY()
	int32 SchemaVersion = 0;

	UPROPERTY()
	TArray<FYijianStatusDefinition> Statuses;
};
