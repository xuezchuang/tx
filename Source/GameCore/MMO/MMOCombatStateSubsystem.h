#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Domain/CombatTypes.h"
#include "MMO/Domain/SkillEventWireProtocol.h"
#include "MMO/Domain/SkillEventWireProtocolV2.h"
#include "MMO/Domain/SkillTypes.h"
#include "MMO/Domain/WorldTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOCombatStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOCombatFeedChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOMonsterStateChangedSignature, int64, EntityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOStatusEffectsChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOThreatTableChangedSignature, int64, OwnerEntityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOSkillCastsChangedSignature, int64, CasterEntityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMMORuntimeResourceChangedSignature,
	int64, EntityId,
	EMMOClientResourceType, ResourceType);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMORuntimeTeleportObservedSignature, int64, EntityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMORuntimeSkillCooldownChangedSignature, int64, SkillId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOCombatStateClearedSignature);

enum class EMMORuntimeEventBatchApplyResult : uint8
{
	Applied,
	IgnoredOld,
	NeedsRecovery,
	Invalid
};

USTRUCT(BlueprintType)
struct GAMECORE_API FMMOClientRuntimeResourceState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 EventSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 CastId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int32 SkillLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Target;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	EMMOClientResourceType ResourceType = EMMOClientResourceType::Health;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double Delta = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	double ValueAfter = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 OccurredAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMECORE_API FMMOClientRuntimeTeleportView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 EventSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 CastId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int32 SkillLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FMMOClientEntityRef Entity;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	FVector Destination = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 OccurredAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMECORE_API FMMOClientRuntimeSkillCooldownState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 EventSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CastId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 SkillLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	FMMOClientEntityRef Source;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 CooldownGroupId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 AvailableCharges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 MaximumCharges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 ReadyAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 NextChargeAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 GlobalReadyAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 OccurredAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 ServerTimestampMs = 0;
};

USTRUCT(BlueprintType)
struct GAMECORE_API FMMOClientRuntimeRecoveryApplied
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 LastEventSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int64 ServerTimestampMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Combat")
	int32 RemainingSkillEnergy = 0;
};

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

	UPROPERTY(BlueprintAssignable, Category = "MMO|Combat")
	FOnMMORuntimeResourceChangedSignature OnRuntimeResourceChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Combat")
	FOnMMORuntimeTeleportObservedSignature OnRuntimeTeleportObserved;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Skill")
	FOnMMORuntimeSkillCooldownChangedSignature OnRuntimeSkillCooldownChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Combat")
	FOnMMOCombatStateClearedSignature OnCombatStateCleared;

	bool ApplyMonsterSnapshot(const mmo::MonsterInstanceState& Snapshot, FString& OutError);
	bool ApplyDamageEvent(const mmo::DamageEvent& Event, FString& OutError);
	bool ApplyHealingEvent(const mmo::HealingEvent& Event, FString& OutError);
	bool ApplyStatusEffectApplied(const mmo::StatusEffectAppliedEvent& Event, FString& OutError);
	bool ApplyStatusEffectRemoved(const mmo::StatusEffectRemovedEvent& Event, FString& OutError);
	bool ApplyThreatTable(const mmo::ThreatTableState& Snapshot, FString& OutError);
	bool ApplyThreatChanged(const mmo::ThreatChangedEvent& Event, FString& OutError);
	bool ApplySkillCastEvent(const mmo::SkillCastEvent& Event, FString& OutError);
	EMMORuntimeEventBatchApplyResult ApplyRuntimeEventBatch(
		const mmo::skill_event_wire::RuntimeEventBatch& Batch, FString& OutError);
	bool EstablishRuntimeV2Baseline(
		const mmo::skill_event_wire::v2::RuntimeIdentity& Identity,
		uint64 RuntimeRevision,
		FString& OutError);
	EMMORuntimeEventBatchApplyResult ApplyRuntimeEventTransactionV2(
		const mmo::skill_event_wire::v2::RuntimeEventTransaction& Transaction,
		const FMMOClientSkillBook& ActiveSkillBook,
		FString& OutError);

	bool BeginRuntimeRecovery(
		mmo::RequestId RequestId, double DeadlineSeconds, FString& OutError);
	bool ExpireRuntimeRecovery(double CurrentTimeSeconds);
	void CancelRuntimeRecovery();
	bool HasPendingRuntimeRecovery() const { return PendingRecoveryRequestId != 0; }
	uint64 GetPendingRuntimeRecoveryRequestId() const { return PendingRecoveryRequestId; }
	bool ApplyRuntimeRecoverySnapshot(
		const mmo::skill_event_wire::RecoverySnapshot& Snapshot,
		FMMOClientRuntimeRecoveryApplied& OutApplied,
		FString& OutError);

	void ClearAuthoritativeCombatState();

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	TArray<FMMOClientCombatFeedEntry> GetCombatFeed() const { return CombatFeed; }

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	int64 GetLastEventSequence() const { return LastEventSequence; }

	uint64 GetLastRuntimeRevision() const { return LastRuntimeRevision; }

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

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	bool FindRuntimeResourceState(
		int64 EntityId,
		EMMOClientResourceType ResourceType,
		FMMOClientRuntimeResourceState& OutState) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	bool FindLatestRuntimeTeleport(
		int64 EntityId, FMMOClientRuntimeTeleportView& OutTeleport) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Combat")
	bool FindRuntimeStatusLevel(int64 EffectInstanceId, int32& OutStatusLevel) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool FindRuntimeSkillCooldownState(
		int64 SkillId, FMMOClientRuntimeSkillCooldownState& OutState) const;

private:
	EMMORuntimeEventBatchApplyResult ApplyRuntimeEventsStaged(
		const std::vector<mmo::skill_event_wire::RuntimeEvent>& Events,
		uint64 LatestSequence,
		const std::vector<mmo::skill_event_wire::v2::RuntimeEvent>* V2Events,
		const FMMOClientSkillBook* ActiveSkillBook,
		int64 ServerTimestampMs,
		uint64 RuntimeRevision,
		FString& OutError);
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
	TArray<FMMOClientRuntimeResourceState> RuntimeResources;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Combat")
	TArray<FMMOClientRuntimeTeleportView> RuntimeTeleports;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	TArray<FMMOClientRuntimeSkillCooldownState> RuntimeSkillCooldowns;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Combat")
	int64 LastEventSequence = 0;

	uint64 LastRuntimeRevision = 0;
	mmo::skill_event_wire::v2::RuntimeIdentity RuntimeV2Identity{};

	int32 MaximumCombatFeedEntries = 256;
	int32 MaximumSkillCastEntries = 128;
	int32 MaximumRuntimeProjectionEntries = 256;
	TMap<int64, int32> MonsterIndexByEntityId;
	TMap<int64, int32> StatusIndexByInstanceId;
	TMap<int64, int32> ThreatIndexByOwnerId;
	TMap<int64, int32> SkillCastIndexByCastId;
	TMap<int64, int32> RuntimeStatusLevelByInstanceId;
	uint64 PendingRecoveryRequestId = 0;
	int64 PendingRecoveryLastSequence = 0;
	double PendingRecoveryDeadlineSeconds = 0.0;
};
