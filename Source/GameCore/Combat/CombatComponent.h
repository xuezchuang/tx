#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RPGTypes.h"
#include "CombatComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTargetKilledSignature, AActor*, TargetActor, FString, TargetConfigId);

UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class GAMECORE_API UCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatComponent();

	UPROPERTY(BlueprintAssignable, Category = "RPG|Combat")
	FOnTargetKilledSignature OnTargetKilled;

	UFUNCTION(BlueprintCallable, Category = "RPG|Combat")
	bool BasicAttack();

	UFUNCTION(BlueprintCallable, Category = "RPG|Combat")
	bool ExecuteSkill(const FSkillConfigRow& SkillConfig);

	UFUNCTION(BlueprintCallable, Category = "RPG|Combat")
	bool ApplyDamageToActor(AActor* TargetActor, float SkillPower, const FString& SourceId);

	UFUNCTION(BlueprintCallable, Category = "RPG|Combat")
	void ConfigureBasicAttack(float InRange, float InRadius, float InCooldown);

	void SetAuthoritativeCombatMode(bool bEnabled) { bAuthoritativeCombatMode = bEnabled; }

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	bool IsAuthoritativeCombatMode() const { return bAuthoritativeCombatMode; }

private:
	UPROPERTY(EditAnywhere, Category = "RPG|Combat")
	float BasicAttackRange = 180.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Combat")
	float BasicAttackRadius = 90.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Combat")
	float BasicAttackCooldown = 0.8f;

	float LastBasicAttackTime = -1000.0f;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Combat")
	bool bAuthoritativeCombatMode = false;

	bool DealAreaDamage(const FString& SourceId, float SkillPower, float Range, float Radius);
	void CollectTargets(float Range, float Radius, TArray<AActor*>& OutTargets) const;
	bool IsHostileTarget(AActor* Candidate) const;
};
