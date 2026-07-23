#include "Config/ConfigManager.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include <initializer_list>
#include <openssl/sha.h>

namespace
{
constexpr int64 PhaseOneCoreLoopSkillId = 11102;
constexpr double ExpectedYijianRangeUnitCentimeters = 100.0;

bool IsOneOf(const FString& Value, const std::initializer_list<const TCHAR*> Allowed)
{
	for (const TCHAR* Candidate : Allowed)
	{
		if (Value.Equals(Candidate, ESearchCase::CaseSensitive)) return true;
	}
	return false;
}

bool IsKnownEffectShape(const FYijianSkillEffectConfig& Effect)
{
	return IsOneOf(Effect.EffectType,
		{TEXT("ApplyStatus"), TEXT("Damage"), TEXT("Dispel"), TEXT("HitBonus"),
			TEXT("ModifyResource"), TEXT("RemoveStatus"), TEXT("Teleport")})
		&& IsOneOf(Effect.Trigger,
			{TEXT("AfterTeleport"), TEXT("ForThisSkillHitCheck"),
				TEXT("OnBasicAttackWhileStatusActive"), TEXT("OnCastComplete"),
				TEXT("OnCastStart"), TEXT("OnEachPeriodicDamageImpact"),
				TEXT("OnImpact"), TEXT("OnPeriodicAutoAttackImpact"),
				TEXT("PeriodicAreaAfterCast"),
				TEXT("PeriodicNearestHostileWhileStatusActive"),
				TEXT("PeriodicWhileStatusActive"), TEXT("WhileLearned"),
				TEXT("WhileWeaponRequirementMet")})
		&& IsOneOf(Effect.Target,
			{TEXT("BasicAttackTarget"), TEXT("EachDamagedTarget"),
				TEXT("HostilesInAreaAroundSelf"), TEXT("HostilesInAreaAroundTarget"),
				TEXT("HostilesInSmallAreaAroundTarget"), TEXT("NearestHostile"),
				TEXT("NonHostileInAreaAroundTarget"), TEXT("SelectedFriendlyTarget"),
				TEXT("SelectedTarget"), TEXT("Self"), TEXT("StatusOwner")})
		&& IsOneOf(Effect.DamageType,
			{TEXT("Fire"), TEXT("None"), TEXT("Slash"), TEXT("Unknown"),
				TEXT("Water"), TEXT("Wind"), TEXT("Yuan")});
}

bool AppendNormalizedConfigFingerprint(const FString& FileName, uint64& InOutFingerprint)
{
	const FString FullPath = FPaths::Combine(
		FPaths::ProjectConfigDir(), TEXT("GameData"), FileName);
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FullPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to fingerprint config file: %s"), *FullPath);
		return false;
	}

	for (const uint8 Byte : Bytes)
	{
		// Git normalizes the NAS copy to LF while Windows commonly reads CRLF.
		if (Byte == static_cast<uint8>('\r')) continue;
		InOutFingerprint ^= Byte;
		InOutFingerprint *= 1099511628211ull;
	}
	// JSON cannot contain a raw NUL byte. Hashing one between files makes the
	// ordered pair unambiguous without making line-ending differences matter.
	InOutFingerprint ^= 0u;
	InOutFingerprint *= 1099511628211ull;
	return true;
}

bool LoadYijianCatalogFingerprint(uint64& OutFingerprint)
{
	uint64 Fingerprint = 14695981039346656037ull;
	if (!AppendNormalizedConfigFingerprint(TEXT("YijianSkillConfig.json"), Fingerprint)
		|| !AppendNormalizedConfigFingerprint(TEXT("YijianStatusConfig.json"), Fingerprint))
	{
		OutFingerprint = 0;
		return false;
	}
	Fingerprint &= static_cast<uint64>(MAX_int64);
	if (Fingerprint == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Yijian catalog fingerprint cannot be zero."));
		OutFingerprint = 0;
		return false;
	}
	OutFingerprint = Fingerprint;
	return true;
}

bool LoadRawConfigSha256(const FString& FileName, FString& OutSha256)
{
	const FString FullPath = FPaths::Combine(
		FPaths::ProjectConfigDir(), TEXT("GameData"), FileName);
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FullPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to hash config file: %s"), *FullPath);
		return false;
	}
	uint8 Digest[SHA256_DIGEST_LENGTH];
	if (SHA256(Bytes.GetData(), static_cast<size_t>(Bytes.Num()), Digest) == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to calculate SHA-256: %s"), *FullPath);
		return false;
	}
	OutSha256 = BytesToHex(Digest, SHA256_DIGEST_LENGTH);
	return true;
}

bool LoadYijianCatalogManifest(const int32 SkillCount, const int32 StatusCount,
	const uint64 Fingerprint, int32& OutCatalogVersion)
{
	OutCatalogVersion = 0;
	const FString FullPath = FPaths::Combine(FPaths::ProjectConfigDir(),
		TEXT("GameData"), TEXT("YijianCatalogManifest.json"));
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FullPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to read Yijian manifest: %s"), *FullPath);
		return false;
	}
	TSharedPtr<FJsonObject> Manifest;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, Manifest) || !Manifest.IsValid()
		|| Manifest->Values.Num() != 10)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Invalid Yijian manifest JSON: %s"), *FullPath);
		return false;
	}
	static const TCHAR* RequiredFields[] = {
		TEXT("ManifestFormatVersion"), TEXT("AlgorithmVersion"),
		TEXT("FingerprintAlgorithm"), TEXT("SchemaVersion"),
		TEXT("CatalogVersion"), TEXT("SkillConfigSha256"),
		TEXT("StatusConfigSha256"), TEXT("CompatibilityFingerprint"),
		TEXT("SkillCount"), TEXT("StatusCount")};
	for (const TCHAR* Field : RequiredFields)
	{
		if (!Manifest->HasField(Field))
		{
			UE_LOG(LogTemp, Error, TEXT("[RPG] Yijian manifest field missing: %s"), Field);
			return false;
		}
	}
	int32 ManifestFormatVersion = 0;
	int32 AlgorithmVersion = 0;
	int32 SchemaVersion = 0;
	int32 CatalogVersion = 0;
	int32 ManifestSkillCount = 0;
	int32 ManifestStatusCount = 0;
	FString FingerprintAlgorithm;
	FString SkillSha256;
	FString StatusSha256;
	FString ManifestFingerprint;
	if (!Manifest->TryGetNumberField(TEXT("ManifestFormatVersion"), ManifestFormatVersion)
		|| !Manifest->TryGetNumberField(TEXT("AlgorithmVersion"), AlgorithmVersion)
		|| !Manifest->TryGetNumberField(TEXT("SchemaVersion"), SchemaVersion)
		|| !Manifest->TryGetNumberField(TEXT("CatalogVersion"), CatalogVersion)
		|| !Manifest->TryGetNumberField(TEXT("SkillCount"), ManifestSkillCount)
		|| !Manifest->TryGetNumberField(TEXT("StatusCount"), ManifestStatusCount)
		|| !Manifest->TryGetStringField(TEXT("FingerprintAlgorithm"), FingerprintAlgorithm)
		|| !Manifest->TryGetStringField(TEXT("SkillConfigSha256"), SkillSha256)
		|| !Manifest->TryGetStringField(TEXT("StatusConfigSha256"), StatusSha256)
		|| !Manifest->TryGetStringField(TEXT("CompatibilityFingerprint"), ManifestFingerprint)
		|| ManifestFormatVersion != 1 || AlgorithmVersion != 1 || SchemaVersion != 2
		|| CatalogVersion <= 0 || ManifestSkillCount != SkillCount
		|| ManifestStatusCount != StatusCount
		|| FingerprintAlgorithm != TEXT("fnv1a64-cr-stripped-ordered-pair-v1"))
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Yijian manifest identity is invalid."));
		return false;
	}
	FString ActualSkillSha256;
	FString ActualStatusSha256;
	if (!LoadRawConfigSha256(TEXT("YijianSkillConfig.json"), ActualSkillSha256)
		|| !LoadRawConfigSha256(TEXT("YijianStatusConfig.json"), ActualStatusSha256))
	{
		return false;
	}
	const FString ActualFingerprint = FString::Printf(
		TEXT("0x%016llX"), static_cast<unsigned long long>(Fingerprint));
	if (!SkillSha256.Equals(ActualSkillSha256, ESearchCase::IgnoreCase)
		|| !StatusSha256.Equals(ActualStatusSha256, ESearchCase::IgnoreCase)
		|| !ManifestFingerprint.Equals(ActualFingerprint, ESearchCase::IgnoreCase))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Yijian manifest does not match the packaged catalog."));
		return false;
	}
	OutCatalogVersion = CatalogVersion;
	return true;
}

template <typename TObject>
bool LoadConfigObject(const FString& FileName, TObject& OutObject)
{
	const FString FullPath = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("GameData"), FileName);
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FullPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to read config file: %s"), *FullPath);
		return false;
	}

	TSharedPtr<FJsonObject> RootObject;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to parse config object: %s"), *FullPath);
		return false;
	}
	if (!FJsonObjectConverter::JsonObjectToUStruct(
		RootObject.ToSharedRef(), TObject::StaticStruct(), &OutObject, 0, 0))
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to convert config object: %s"), *FullPath);
		return false;
	}
	return true;
}

template <typename TRow, typename TKeyGetter>
bool LoadConfigRows(const FString& FileName, TMap<FString, TRow>& OutRows, TKeyGetter KeyGetter)
{
	const FString FullPath = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("GameData"), FileName);
	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FullPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to read config file: %s"), *FullPath);
		return false;
	}

	TArray<TSharedPtr<FJsonValue>> RowValues;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	TSharedPtr<FJsonValue> RootValue;
	if (!FJsonSerializer::Deserialize(Reader, RootValue) || !RootValue.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to parse config file: %s"), *FullPath);
		return false;
	}

	if (RootValue->Type == EJson::Array)
	{
		RowValues = RootValue->AsArray();
	}
	else if (RootValue->Type == EJson::Object)
	{
		const TSharedPtr<FJsonObject> RootObject = RootValue->AsObject();
		const TArray<TSharedPtr<FJsonValue>>* RowsPtr = nullptr;
		if (!RootObject->TryGetArrayField(TEXT("Rows"), RowsPtr) || !RowsPtr)
		{
			UE_LOG(LogTemp, Error, TEXT("[RPG] Config object missing Rows array: %s"), *FullPath);
			return false;
		}
		RowValues = *RowsPtr;
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Config root must be an array or an object with Rows: %s"), *FullPath);
		return false;
	}

	OutRows.Reset();
	bool bAllRowsValid = true;
	for (const TSharedPtr<FJsonValue>& RowValue : RowValues)
	{
		if (!RowValue.IsValid() || RowValue->Type != EJson::Object)
		{
			bAllRowsValid = false;
			continue;
		}

		TRow Row;
		if (!FJsonObjectConverter::JsonObjectToUStruct(RowValue->AsObject().ToSharedRef(), TRow::StaticStruct(), &Row, 0, 0))
		{
			UE_LOG(LogTemp, Warning, TEXT("[RPG] Failed to convert one row in %s"), *FullPath);
			bAllRowsValid = false;
			continue;
		}

		const FString Key = KeyGetter(Row);
		if (Key.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("[RPG] Ignored config row with empty key in %s"), *FullPath);
			bAllRowsValid = false;
			continue;
		}

		OutRows.Add(Key, Row);
	}

	UE_LOG(LogTemp, Log, TEXT("[RPG] Loaded %d rows from %s"), OutRows.Num(), *FullPath);
	return bAllRowsValid;
}

ESkillTargetType ToLegacyTargetType(const FString& TargetMode, const FString& TargetRelation)
{
	if (TargetMode.Equals(TEXT("Self"), ESearchCase::IgnoreCase)
		|| TargetMode.Equals(TEXT("AreaAroundSelf"), ESearchCase::IgnoreCase))
	{
		return ESkillTargetType::Self;
	}
	if (TargetRelation.Equals(TEXT("Friendly"), ESearchCase::IgnoreCase)
		|| TargetRelation.Equals(TEXT("NonHostile"), ESearchCase::IgnoreCase))
	{
		return ESkillTargetType::Ally;
	}
	if (TargetMode.Equals(TEXT("GroundPoint"), ESearchCase::IgnoreCase)
		|| TargetMode.Equals(TEXT("AreaAroundTarget"), ESearchCase::IgnoreCase))
	{
		return ESkillTargetType::Ground;
	}
	return ESkillTargetType::Enemy;
}

ESkillRangeType ToLegacyRangeType(const FString& TargetMode, const FYijianSkillLevelConfig& Level)
{
	if (TargetMode.StartsWith(TEXT("Area")) || Level.RadiusUnits > 0.0)
	{
		return ESkillRangeType::Area;
	}
	return Level.RangeUnits > 4.0 ? ESkillRangeType::Ranged : ESkillRangeType::Melee;
}
}

void UConfigManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadAllConfigs();
}

bool UConfigManager::LoadAllConfigs()
{
	bool bOk = true;
	bOk &= LoadConfigRows<FSkillConfigRow>(TEXT("SkillConfig.json"), SkillConfigs, [](const FSkillConfigRow& Row) { return Row.SkillId; });
	bOk &= LoadConfigRows<FMonsterConfigRow>(TEXT("MonsterConfig.json"), MonsterConfigs, [](const FMonsterConfigRow& Row) { return Row.MonsterId; });
	bOk &= LoadConfigRows<FQuestConfigRow>(TEXT("QuestConfig.json"), QuestConfigs, [](const FQuestConfigRow& Row) { return Row.QuestId; });
	bOk &= LoadConfigRows<FItemConfigRow>(TEXT("ItemConfig.json"), ItemConfigs, [](const FItemConfigRow& Row) { return Row.ItemId; });
	bOk &= LoadConfigRows<FEquipmentConfigRow>(TEXT("EquipmentConfig.json"), EquipmentConfigs, [](const FEquipmentConfigRow& Row) { return Row.EquipmentId; });

	FYijianSkillCatalog LoadedSkills;
	FYijianStatusCatalog LoadedStatuses;
	bOk &= LoadConfigObject(TEXT("YijianSkillConfig.json"), LoadedSkills);
	YijianSkillCatalogFingerprint = 0;
	bOk &= LoadYijianCatalogFingerprint(YijianSkillCatalogFingerprint);
	bOk &= LoadConfigObject(TEXT("YijianStatusConfig.json"), LoadedStatuses);
	YijianRangeUnitCentimeters = LoadedSkills.RangeUnitCentimeters;
	bYijianRangeUnitScaleConfirmed = LoadedSkills.RangeUnitScaleConfirmed;
	bYijianLearningRulesConfirmed = LoadedSkills.LearningRulesConfirmed;
	YijianSkillCatalogVersion = 0;
	bOk &= LoadYijianCatalogManifest(LoadedSkills.Skills.Num(),
		LoadedStatuses.Statuses.Num(), YijianSkillCatalogFingerprint,
		YijianSkillCatalogVersion);

	YijianSkillCatalog.Reset();
	YijianSkillsByCode.Reset();
	YijianSkillCodeByNumericId.Reset();
	YijianStatusesById.Reset();
	YijianStatusIdByNumericId.Reset();
	if (LoadedSkills.SchemaVersion != 2 || LoadedSkills.Faction != TEXT("Yijian")
		|| LoadedSkills.RangeUnitCentimeters != ExpectedYijianRangeUnitCentimeters
		|| LoadedSkills.Skills.Num() != 21)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Yijian skill catalog must be schema 2 with exactly 21 skills (got %d)."),
			LoadedSkills.Skills.Num());
		bOk = false;
	}
	if (LoadedStatuses.SchemaVersion != 2 || LoadedStatuses.Statuses.Num() != 19)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Yijian status catalog must be schema 2 with exactly 19 statuses."));
		bOk = false;
	}

	for (const FYijianStatusDefinition& Status : LoadedStatuses.Statuses)
	{
		bool bStatusValid = Status.NumericStatusId > 0 && !Status.StatusId.IsEmpty()
			&& !YijianStatusesById.Contains(Status.StatusId)
			&& !YijianStatusIdByNumericId.Contains(Status.NumericStatusId)
			&& IsOneOf(Status.Category,
				{TEXT("Buff"), TEXT("Control"), TEXT("DamageOverTime"),
					TEXT("Debuff"), TEXT("Passive")})
			&& IsOneOf(Status.DurationPolicy,
				{TEXT("Fixed"), TEXT("FromSkillEffect"), TEXT("Unknown"),
					TEXT("WhileLearned"), TEXT("WhileRequirementMet")})
			&& ((Status.RemovesOnDamage && Status.RemoveOnDamageChance > 0.0
					&& Status.RemoveOnDamageChance <= 1.0)
				|| (!Status.RemovesOnDamage && FMath::IsNearlyZero(Status.RemoveOnDamageChance)));
		TSet<FString> ExceptionIds;
		for (const FString& ExceptionId : Status.ExclusiveGroupExceptions)
		{
			if (Status.ExclusiveGroup.IsEmpty() || ExceptionId.IsEmpty()
				|| ExceptionIds.Contains(ExceptionId))
			{
				bStatusValid = false;
			}
			ExceptionIds.Add(ExceptionId);
		}
		for (const FYijianStatusModifierConfig& Modifier : Status.Modifiers)
		{
			bStatusValid &= !Modifier.Attribute.IsEmpty()
				&& IsOneOf(Modifier.Operation,
					{TEXT("AddFlat"), TEXT("AddPercent"), TEXT("Override")})
				&& FMath::IsFinite(Modifier.Value);
		}
		if (!bStatusValid)
		{
			UE_LOG(LogTemp, Error, TEXT("[RPG] Invalid Yijian status definition: %s"),
				*Status.StatusId);
			bOk = false;
			continue;
		}
		YijianStatusesById.Add(Status.StatusId, Status);
		YijianStatusIdByNumericId.Add(Status.NumericStatusId, Status.StatusId);
	}

	int32 CoreLoopSkillCount = 0;
	for (const FYijianSkillDefinition& Skill : LoadedSkills.Skills)
	{
		bool bSkillValid = Skill.NumericSkillId > 0 && !Skill.SkillId.IsEmpty()
			&& !Skill.DisplayName.IsEmpty() && !Skill.SchoolId.IsEmpty()
			&& IsOneOf(Skill.Category, {TEXT("Active"), TEXT("Passive")})
			&& IsOneOf(Skill.TargetMode,
				{TEXT("AreaAroundSelf"), TEXT("AreaAroundTarget"), TEXT("None"),
					TEXT("Self"), TEXT("SingleEntity")})
			&& IsOneOf(Skill.TargetRelation,
				{TEXT("Friendly"), TEXT("Hostile"), TEXT("NonHostile"), TEXT("Self")})
			&& IsOneOf(Skill.ImplementationState,
				{TEXT("Preview"), TEXT("CoreLoop"), TEXT("FullyExecutable")})
			&& !YijianSkillsByCode.Contains(Skill.SkillId)
			&& !YijianSkillCodeByNumericId.Contains(Skill.NumericSkillId);
		const FYijianSkillLevelConfig* ReferenceLevel = Skill.GetReferenceLevelDefinition();
		const bool bFullyExecutable = Skill.IsRuntimeFullyExecutable();
		if (!Skill.IsPassive())
		{
			bSkillValid &= ReferenceLevel != nullptr
				&& ReferenceLevel->Level > 0
				&& ReferenceLevel->SkillEnergyCost >= 0
				&& ReferenceLevel->CastTimeMs >= 0
				&& ReferenceLevel->CooldownMs >= 0
				&& ReferenceLevel->GlobalCooldownMs > 0;
		}
		if (Skill.ImplementationState.Equals(TEXT("CoreLoop"), ESearchCase::CaseSensitive))
		{
			++CoreLoopSkillCount;
			bSkillValid &= Skill.NumericSkillId == PhaseOneCoreLoopSkillId
				&& !Skill.IsPassive() && Skill.ReferenceLevelConfirmed
				&& ReferenceLevel != nullptr;
		}
		if (!IsOneOf(Skill.RequiredWeaponEvidence,
			{TEXT("Confirmed"), TEXT("Unknown")}))
		{
			bSkillValid = false;
		}
		if (!IsOneOf(Skill.LearningRulesEvidence,
			{TEXT("Confirmed"), TEXT("Unknown")}))
		{
			bSkillValid = false;
		}
		if (Skill.LearningRulesEvidence == TEXT("Unknown"))
		{
			bSkillValid &= Skill.MaximumLevel == 0 && Skill.LearningRules.IsEmpty();
		}
		else
		{
			bSkillValid &= Skill.MaximumLevel > 0
				&& Skill.LearningRules.Num() == Skill.MaximumLevel;
			TSet<int32> TargetLevels;
			for (const FYijianSkillLearningRuleConfig& Rule : Skill.LearningRules)
			{
				bool bRuleValid = Rule.TargetLevel > 0
					&& Rule.TargetLevel <= Skill.MaximumLevel
					&& Rule.RequiredCharacterLevel >= 0
					&& Rule.SkillPointCost >= 0
					&& !TargetLevels.Contains(Rule.TargetLevel);
				TargetLevels.Add(Rule.TargetLevel);
				TSet<FString> CurrencyIds;
				for (const FYijianSkillCurrencyCostConfig& Cost : Rule.CurrencyCosts)
				{
					bRuleValid &= !Cost.CurrencyId.IsEmpty() && Cost.Amount > 0
						&& !CurrencyIds.Contains(Cost.CurrencyId);
					CurrencyIds.Add(Cost.CurrencyId);
				}
				TSet<int64> RequiredSkillIds;
				for (const FYijianRequiredSkillConfig& Required : Rule.RequiredSkills)
				{
					bRuleValid &= Required.NumericSkillId > 0
						&& Required.NumericSkillId != Skill.NumericSkillId
						&& Required.MinimumLevel > 0
						&& !RequiredSkillIds.Contains(Required.NumericSkillId);
					RequiredSkillIds.Add(Required.NumericSkillId);
				}
				TSet<int64> RequiredQuestIds;
				for (const int64 QuestId : Rule.RequiredQuestIds)
				{
					bRuleValid &= QuestId > 0 && !RequiredQuestIds.Contains(QuestId);
					RequiredQuestIds.Add(QuestId);
				}
				bSkillValid &= bRuleValid;
			}
		}
		if (LoadedSkills.LearningRulesConfirmed
			&& Skill.LearningRulesEvidence != TEXT("Confirmed"))
		{
			bSkillValid = false;
		}
		const bool bRequiresRange = Skill.TargetMode == TEXT("SingleEntity")
			|| Skill.TargetMode == TEXT("AreaAroundTarget");
		const bool bRequiresRadius = Skill.TargetMode == TEXT("AreaAroundSelf")
			|| Skill.TargetMode == TEXT("AreaAroundTarget");
		bool bHasExecutionDataGap = !Skill.ReferenceLevelConfirmed
			|| ((bRequiresRange || bRequiresRadius)
				&& !LoadedSkills.RangeUnitScaleConfirmed)
			|| Skill.RequiredWeaponEvidence == TEXT("Unknown")
			|| ReferenceLevel == nullptr;
		for (const FYijianSkillLevelConfig& Level : Skill.Levels)
		{
			if (!IsOneOf(Level.SkillEnergyCostEvidence,
				{TEXT("Confirmed"), TEXT("Unknown"), TEXT("NotApplicable")}))
			{
				bSkillValid = false;
			}
			if (!Skill.IsPassive()
				&& Level.SkillEnergyCostEvidence != TEXT("Confirmed"))
			{
				bHasExecutionDataGap = true;
			}
			if (!Skill.IsPassive() && Level.SkillEnergyCost == 0
				&& Level.SkillEnergyCostEvidence == TEXT("Confirmed"))
			{
				// Schema 2 has no confirmed zero-cost active skill in the source data.
				bSkillValid = false;
			}
			if (bRequiresRange && Level.RangeUnits <= 0.0)
			{
				bHasExecutionDataGap = true;
			}
			if (bRequiresRadius && Level.RadiusUnits <= 0.0)
			{
				bHasExecutionDataGap = true;
			}
			TSet<FString> EffectIds;
			for (const FYijianSkillEffectConfig& Effect : Level.Effects)
			{
				if (Effect.EffectId.IsEmpty() || EffectIds.Contains(Effect.EffectId)
					|| !IsKnownEffectShape(Effect)
					|| Effect.ProcChance < 0.0 || Effect.ProcChance > 1.0
					|| (!Effect.ProcChanceFinal && (Effect.FullChanceTargetLevelMax <= 0
						|| Effect.AboveThresholdProcPolicy.IsEmpty())))
				{
					bSkillValid = false;
				}
				EffectIds.Add(Effect.EffectId);
				if (!Effect.StatusId.IsEmpty() && !YijianStatusesById.Contains(Effect.StatusId))
				{
					UE_LOG(LogTemp, Error, TEXT("[RPG] Skill %s references unknown status %s."),
						*Skill.SkillId, *Effect.StatusId);
					bSkillValid = false;
				}
				if (Effect.EffectType == TEXT("Damage") && !Level.DamageValuesFinal)
				{
					bHasExecutionDataGap = true;
				}
				if (!Effect.ProcChanceFinal)
				{
					bHasExecutionDataGap = true;
				}
				const bool bSelectsAreaTargets =
					Effect.Target == TEXT("HostilesInAreaAroundSelf")
					|| Effect.Target == TEXT("HostilesInAreaAroundTarget")
					|| Effect.Target == TEXT("HostilesInSmallAreaAroundTarget")
					|| Effect.Target == TEXT("NonHostileInAreaAroundTarget");
				if (bSelectsAreaTargets && Effect.MaxTargets <= 0)
				{
					bHasExecutionDataGap = true;
				}
				if (Effect.EffectType == TEXT("ApplyStatus") && Effect.DurationMs <= 0)
				{
					const FYijianStatusDefinition* Status =
						YijianStatusesById.Find(Effect.StatusId);
					if (!Status
						|| (Status->DurationPolicy != TEXT("WhileLearned")
							&& Status->DurationPolicy != TEXT("WhileRequirementMet")))
					{
						bHasExecutionDataGap = true;
					}
				}
			}
		}
		if (bFullyExecutable && bHasExecutionDataGap)
		{
			UE_LOG(LogTemp, Error,
				TEXT("[RPG] Fully executable Yijian skill still has unconfirmed data: %s"),
				*Skill.SkillId);
			bSkillValid = false;
		}
		if (!bSkillValid)
		{
			UE_LOG(LogTemp, Error, TEXT("[RPG] Invalid Yijian skill definition: %s (%lld)"),
				*Skill.SkillId, Skill.NumericSkillId);
			bOk = false;
			continue;
		}

		YijianSkillCatalog.Add(Skill);
		YijianSkillsByCode.Add(Skill.SkillId, Skill);
		YijianSkillCodeByNumericId.Add(Skill.NumericSkillId, Skill.SkillId);

		// Keep the existing local combat/UI path working while it migrates to the
		// rich catalog. Damage values remain reference-only and server-owned online.
		if (ReferenceLevel)
		{
			FSkillConfigRow Compatibility;
			Compatibility.SkillId = Skill.SkillId;
			Compatibility.DisplayName = Skill.DisplayName;
			Compatibility.IconTexturePath = Skill.IconTexturePath;
			Compatibility.ManaCost = static_cast<float>(ReferenceLevel->SkillEnergyCost);
			Compatibility.Cooldown = static_cast<float>(ReferenceLevel->CooldownMs) / 1000.0f;
			Compatibility.SkillPower = ReferenceLevel->DamageValuesFinal
				? static_cast<float>(ReferenceLevel->PowerPercent) : 0.0f;
			Compatibility.Range = static_cast<float>(
				ReferenceLevel->RangeUnits * LoadedSkills.RangeUnitCentimeters);
			Compatibility.Radius = static_cast<float>(
				ReferenceLevel->RadiusUnits * LoadedSkills.RangeUnitCentimeters);
			Compatibility.TargetType = ToLegacyTargetType(Skill.TargetMode, Skill.TargetRelation);
			Compatibility.RangeType = ToLegacyRangeType(Skill.TargetMode, *ReferenceLevel);
			SkillConfigs.Add(Skill.SkillId, Compatibility);
		}
	}
	if (CoreLoopSkillCount != 1)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Phase-one Yijian catalog must expose exactly one CoreLoop skill (got %d)."),
			CoreLoopSkillCount);
		bOk = false;
	}
	YijianSkillCatalog.Sort([](const FYijianSkillDefinition& Left, const FYijianSkillDefinition& Right)
	{
		return Left.NumericSkillId < Right.NumericSkillId;
	});

	ItemIdToEquipmentId.Reset();
	for (const TPair<FString, FEquipmentConfigRow>& Pair : EquipmentConfigs)
	{
		if (!Pair.Value.ItemId.IsEmpty())
		{
			ItemIdToEquipmentId.Add(Pair.Value.ItemId, Pair.Key);
		}
	}

	bLoaded = bOk;
	return bLoaded;
}

bool UConfigManager::ReloadConfigs()
{
	UE_LOG(LogTemp, Log, TEXT("[RPG] Reloading game configs"));
	return LoadAllConfigs();
}

const FSkillConfigRow* UConfigManager::GetSkillConfig(const FString& SkillId) const
{
	return SkillConfigs.Find(SkillId);
}

const FMonsterConfigRow* UConfigManager::GetMonsterConfig(const FString& MonsterId) const
{
	return MonsterConfigs.Find(MonsterId);
}

const FQuestConfigRow* UConfigManager::GetQuestConfig(const FString& QuestId) const
{
	return QuestConfigs.Find(QuestId);
}

const FItemConfigRow* UConfigManager::GetItemConfig(const FString& ItemId) const
{
	return ItemConfigs.Find(ItemId);
}

const FEquipmentConfigRow* UConfigManager::GetEquipmentConfig(const FString& EquipmentId) const
{
	return EquipmentConfigs.Find(EquipmentId);
}

const FEquipmentConfigRow* UConfigManager::GetEquipmentConfigByItemId(const FString& ItemId) const
{
	const FString* EquipmentId = ItemIdToEquipmentId.Find(ItemId);
	return EquipmentId ? EquipmentConfigs.Find(*EquipmentId) : nullptr;
}

const FYijianSkillDefinition* UConfigManager::GetYijianSkillConfig(const FString& SkillId) const
{
	return YijianSkillsByCode.Find(SkillId);
}

const FYijianSkillDefinition* UConfigManager::GetYijianSkillConfigByNumericId(const int64 NumericSkillId) const
{
	const FString* SkillId = YijianSkillCodeByNumericId.Find(NumericSkillId);
	return SkillId ? YijianSkillsByCode.Find(*SkillId) : nullptr;
}

const FYijianStatusDefinition* UConfigManager::GetYijianStatusConfig(const FString& StatusId) const
{
	return YijianStatusesById.Find(StatusId);
}

const FYijianStatusDefinition* UConfigManager::GetYijianStatusConfigByNumericId(
	const int64 NumericStatusId) const
{
	const FString* StatusId = YijianStatusIdByNumericId.Find(NumericStatusId);
	return StatusId ? YijianStatusesById.Find(*StatusId) : nullptr;
}

TArray<FYijianSkillDefinition> UConfigManager::GetYijianSkillsBySchool(const FString& SchoolId) const
{
	TArray<FYijianSkillDefinition> Result;
	for (const FYijianSkillDefinition& Skill : YijianSkillCatalog)
	{
		if (Skill.SchoolId == SchoolId)
		{
			Result.Add(Skill);
		}
	}
	Result.Sort([](const FYijianSkillDefinition& Left, const FYijianSkillDefinition& Right)
	{
		return Left.Order < Right.Order;
	});
	return Result;
}
