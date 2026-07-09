#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGTypes.h"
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

	bool bLoaded = false;
};
