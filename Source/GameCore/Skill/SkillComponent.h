#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkillComponent.generated.h"

UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class GAMECORE_API USkillComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USkillComponent();

	UFUNCTION(BlueprintCallable, Category = "RPG|Skill")
	bool TryCastSkill(const FString& SkillId);

	UFUNCTION(BlueprintPure, Category = "RPG|Skill")
	float GetCooldownRemaining(const FString& SkillId) const;

private:
	UPROPERTY(VisibleAnywhere, Category = "RPG|Skill")
	TMap<FString, float> CooldownEndTimes;
};
