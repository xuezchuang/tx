#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Domain/CombatTypes.h"
#include "MMO/Domain/SkillTypes.h"
#include "MMO/Domain/WorldTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOCombatStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOCombatFeedChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOMonsterStateChangedSignature, int64, EntityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOStatusEffectsChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOThreatTableChangedSignature, int64, OwnerEntityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOSkillCastsChangedSignature, int64, CasterEntityId);

UCLASS()
class GAMECORE_API UMMOCombatStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Combat")
	FOnMMOCombatFeedChangedSignature OnCombatFeedChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Monster")
	FOnMMOMonsterStateChangedSignature OnMonsterStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Combat")
	FOnMMOStatusEffectsChangedSignature OnStatusEffectsChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Combat")
	FOnMMOThreatTableChangedSignature OnThreatTableChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Skill")
	FOnMMOSkillCastsChangedSignature OnSkillCastsChanged;

	bool ApplyMonsterSnapshot(const mmo::MonsterInstanceState& Snapshot, FString& OutError);
	bool ApplyDamageEvent(const mmo::DamageEvent& Event, FString& OutError);
	bool ApplyHealingEvent(const mmo::HealingEvent& Event, FString& OutError);
	bool ApplyStatusEffectApplied(const mmo::StatusEffectAppliedEvent& Event, FString& OutError);
	bool ApplyStatusEffectRemoved(const mmo::StatusEffectRemovedEvent& Event, FString& OutError);
	bool ApplyThreatTable(const mmo::ThreatTableState& Snapshot, FString& OutError);
	bool ApplyThreatChanged(const mmo::ThreatChangedEvent& Event, FString& OutError);
	bool ApplySkillCastEvent(const mmo::SkillCastEvent& Event, FString& OutError);

	void ClearAuthoritativeCombatState();

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	TArray<FMMOClientCombatFeedEntry> GetCombatFeed() const { return CombatFeed; }

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	int64 GetLastEventSequence() const { return LastEventSequence; }

	UFUNCTION(BlueprintPure, Category = "MMO|Monster")
	bool FindMonster(int64 EntityId, FMMOClientMonsterInstance& OutMonster) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Monster")
	TArray<FMMOClientMonsterInstance> GetMonsters() const { return Monsters; }

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	bool FindStatusEffect(int64 EffectInstanceId, FMMOClientStatusEffect& OutEffect) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	TArray<FMMOClientStatusEffect> GetStatusEffectsForTarget(int64 TargetEntityId) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	bool FindThreatTable(int64 OwnerEntityId, FMMOClientThreatTable& OutTable) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool FindSkillCast(int64 CastId, FMMOClientSkillCastState& OutCast) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool FindLatestSkillCastForCaster(int64 CasterEntityId, FMMOClientSkillCastState& OutCast) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	TArray<FMMOClientSkillCastState> GetSkillCasts() const { return SkillCasts; }

private:
	bool AcceptEventSequence(std::uint64_t Sequence, int64& OutSequence, FString& OutError);
	void AddFeedEntry(const FMMOClientCombatFeedEntry& Entry);
	void UpdateMonsterHealth(int64 EntityId, double HealthAfter, bool bLethal, int64 OccurredAtMs);
	void RebuildMonsterIndex();
	void RebuildStatusIndex();
	void RebuildThreatIndex();
	void RebuildSkillCastIndex();

	UPROPERTY(VisibleAnywhere, Category = "MMO|Combat")
	TArray<FMMOClientCombatFeedEntry> CombatFeed;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Monster")
	TArray<FMMOClientMonsterInstance> Monsters;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Combat")
	TArray<FMMOClientStatusEffect> StatusEffects;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Combat")
	TArray<FMMOClientThreatTable> ThreatTables;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	TArray<FMMOClientSkillCastState> SkillCasts;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Combat")
	int64 LastEventSequence = 0;

	int32 MaximumCombatFeedEntries = 256;
	int32 MaximumSkillCastEntries = 128;
	TMap<int64, int32> MonsterIndexByEntityId;
	TMap<int64, int32> StatusIndexByInstanceId;
	TMap<int64, int32> ThreatIndexByOwnerId;
	TMap<int64, int32> SkillCastIndexByCastId;
};
