#pragma once

#include "CoreMinimal.h"

struct FSkillPanelEntryData
{
	int64 NumericSkillId = 0;
	FString SkillId;
	FString DisplayName;
	FString RankText;
	FString SummaryText;
	FString StatsText;
	FString MainDescription;
	FString DetailDescription;
	FString RequirementText;
	FString HintText;
	int32 Level = 0;
	bool bUnlocked = false;
	bool bPassive = false;
	bool bCanBind = true;
	bool bDimmed = false;
};

struct FSkillPanelCategoryData
{
	FString CategoryName;
	FString IconSkillId;
	TArray<FSkillPanelEntryData> Skills;
};
