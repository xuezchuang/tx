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
	const FYijianStatusDefinition* GetYijianStatusConfigByNumericId(int64 NumericStatusId) const;
	TArray<FYijianSkillDefinition> GetYijianSkillsBySchool(const FString& SchoolId) const;
	const TArray<FYijianSkillDefinition>& GetYijianSkillCatalog() const { return YijianSkillCatalog; }
	uint64 GetYijianSkillCatalogFingerprint() const { return YijianSkillCatalogFingerprint; }
	int32 GetYijianSkillCatalogVersion() const { return YijianSkillCatalogVersion; }
	double GetYijianRangeUnitCentimeters() const { return YijianRangeUnitCentimeters; }
	bool IsYijianRangeUnitScaleConfirmed() const { return bYijianRangeUnitScaleConfirmed; }
	bool AreYijianLearningRulesConfirmed() const { return bYijianLearningRulesConfirmed; }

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
	int32 YijianSkillCatalogVersion = 0;
	double YijianRangeUnitCentimeters = 0.0;
	bool bYijianRangeUnitScaleConfirmed = false;
	bool bYijianLearningRulesConfirmed = false;

	UPROPERTY()
	TMap<FString, FYijianStatusDefinition> YijianStatusesById;

	TMap<int64, FString> YijianStatusIdByNumericId;

	bool bLoaded = false;
};
