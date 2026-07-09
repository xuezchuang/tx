#include "Config/ConfigManager.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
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
