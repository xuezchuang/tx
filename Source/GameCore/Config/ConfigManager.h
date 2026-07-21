#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGTypes.h"
#include "Skill/YijianSkillTypes.h"
#include "ConfigManager.generated.h"

UCLASS()
class GAMECORE_API UConfigManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category = "RPG|Config")
	bool LoadAllConfigs();

	UFUNCTION(BlueprintCallable, Category = "RPG|Config")
	bool ReloadConfigs();

	const FSkillConfigRow* GetSkillConfig(const FString& SkillId) const;
	const FMonsterConfigRow* GetMonsterConfig(const FString& MonsterId) const;
	const FQuestConfigRow* GetQuestConfig(const FString& QuestId) const;
	const FItemConfigRow* GetItemConfig(const FString& ItemId) const;
	const FEquipmentConfigRow* GetEquipmentConfig(const FString& EquipmentId) const;
	const FEquipmentConfigRow* GetEquipmentConfigByItemId(const FString& ItemId) const;
	const FYijianSkillDefinition* GetYijianSkillConfig(const FString& SkillId) const;
	const FYijianSkillDefinition* GetYijianSkillConfigByNumericId(int64 NumericSkillId) const;
	const FYijianStatusDefinition* GetYijianStatusConfig(const FString& StatusId) const;
	TArray<FYijianSkillDefinition> GetYijianSkillsBySchool(const FString& SchoolId) const;
	const TArray<FYijianSkillDefinition>& GetYijianSkillCatalog() const { return YijianSkillCatalog; }
	uint64 GetYijianSkillCatalogFingerprint() const { return YijianSkillCatalogFingerprint; }

	UFUNCTION(BlueprintPure, Category = "RPG|Config")
	bool HasLoadedConfigs() const { return bLoaded; }

private:
	UPROPERTY()
	TMap<FString, FSkillConfigRow> SkillConfigs;

	UPROPERTY()
	TMap<FString, FMonsterConfigRow> MonsterConfigs;

	UPROPERTY()
	TMap<FString, FQuestConfigRow> QuestConfigs;

	UPROPERTY()
	TMap<FString, FItemConfigRow> ItemConfigs;

	UPROPERTY()
	TMap<FString, FEquipmentConfigRow> EquipmentConfigs;

	UPROPERTY()
	TMap<FString, FString> ItemIdToEquipmentId;

	UPROPERTY()
	TArray<FYijianSkillDefinition> YijianSkillCatalog;

	UPROPERTY()
	TMap<FString, FYijianSkillDefinition> YijianSkillsByCode;

	TMap<int64, FString> YijianSkillCodeByNumericId;

	uint64 YijianSkillCatalogFingerprint = 0;

	UPROPERTY()
	TMap<FString, FYijianStatusDefinition> YijianStatusesById;

	bool bLoaded = false;
};
