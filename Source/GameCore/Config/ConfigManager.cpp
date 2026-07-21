#include "Config/ConfigManager.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
constexpr int64 PhaseOneCoreLoopSkillId = 11102;

bool LoadNormalizedConfigFingerprint(const FString& FileName, uint64& OutFingerprint)
{
	const FString FullPath = FPaths::Combine(
		FPaths::ProjectConfigDir(), TEXT("GameData"), FileName);
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FullPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to fingerprint config file: %s"), *FullPath);
		return false;
	}

	uint64 Fingerprint = 14695981039346656037ull;
	for (const uint8 Byte : Bytes)
	{
		// Git normalizes the NAS copy to LF while Windows commonly reads CRLF.
		if (Byte == static_cast<uint8>('\r')) continue;
		Fingerprint ^= Byte;
		Fingerprint *= 1099511628211ull;
	}
	Fingerprint &= static_cast<uint64>(MAX_int64);
	if (Fingerprint == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Config fingerprint cannot be zero: %s"), *FullPath);
		return false;
	}
	OutFingerprint = Fingerprint;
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
	bOk &= LoadNormalizedConfigFingerprint(
		TEXT("YijianSkillConfig.json"), YijianSkillCatalogFingerprint);
	bOk &= LoadConfigObject(TEXT("YijianStatusConfig.json"), LoadedStatuses);

	YijianSkillCatalog.Reset();
	YijianSkillsByCode.Reset();
	YijianSkillCodeByNumericId.Reset();
	YijianStatusesById.Reset();
	if (LoadedSkills.SchemaVersion != 1 || LoadedSkills.Faction != TEXT("Yijian")
		|| LoadedSkills.Skills.Num() != 21)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Yijian skill catalog must be schema 1 with exactly 21 skills (got %d)."),
			LoadedSkills.Skills.Num());
		bOk = false;
	}
	if (LoadedStatuses.SchemaVersion != 1 || LoadedStatuses.Statuses.Num() != 19)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Yijian status catalog must be schema 1 with exactly 19 statuses."));
		bOk = false;
	}

	for (const FYijianStatusDefinition& Status : LoadedStatuses.Statuses)
	{
		bool bStatusValid = !Status.StatusId.IsEmpty()
			&& !YijianStatusesById.Contains(Status.StatusId)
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
		if (!bStatusValid)
		{
			UE_LOG(LogTemp, Error, TEXT("[RPG] Invalid Yijian status definition: %s"),
				*Status.StatusId);
			bOk = false;
			continue;
		}
		YijianStatusesById.Add(Status.StatusId, Status);
	}

	int32 CoreLoopSkillCount = 0;
	for (const FYijianSkillDefinition& Skill : LoadedSkills.Skills)
	{
		bool bSkillValid = Skill.NumericSkillId > 0 && !Skill.SkillId.IsEmpty()
			&& !Skill.DisplayName.IsEmpty() && !Skill.SchoolId.IsEmpty()
			&& !YijianSkillsByCode.Contains(Skill.SkillId)
			&& !YijianSkillCodeByNumericId.Contains(Skill.NumericSkillId);
		const FYijianSkillLevelConfig* ReferenceLevel = Skill.GetReferenceLevelDefinition();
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
		else if (!Skill.ImplementationState.Equals(TEXT("Preview"), ESearchCase::CaseSensitive))
		{
			bSkillValid = false;
		}
		for (const FYijianSkillLevelConfig& Level : Skill.Levels)
		{
			TSet<FString> EffectIds;
			for (const FYijianSkillEffectConfig& Effect : Level.Effects)
			{
				if (Effect.EffectId.IsEmpty() || EffectIds.Contains(Effect.EffectId)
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
			}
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
			Compatibility.Range = static_cast<float>(ReferenceLevel->RangeUnits * 100.0);
			Compatibility.Radius = static_cast<float>(ReferenceLevel->RadiusUnits * 100.0);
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
