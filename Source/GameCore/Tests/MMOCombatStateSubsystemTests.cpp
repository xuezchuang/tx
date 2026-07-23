#include "MMO/MMOCombatStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UMMOCombatStateSubsystem* MakeCombatStateSubsystem()
	{
		UGameInstance* GameInstance = NewObject<UGameInstance>();
		return NewObject<UMMOCombatStateSubsystem>(GameInstance);
	}

	mmo::EntityRef MakeEntity(const std::uint64_t Id, const mmo::EntityKind Kind)
	{
		return {mmo::EntityId{Id}, Kind};
	}

	mmo::MonsterInstanceState MakeMonsterSnapshot(const std::uint64_t Revision = 1)
	{
		mmo::MonsterInstanceState Monster;
		Monster.entity_id = mmo::EntityId{5001};
		Monster.definition_id = mmo::MonsterId{401};
		Monster.spawn_id = mmo::SpawnId{301};
		Monster.level = 12;
		Monster.life_state = mmo::MonsterLifeState::Alive;
		Monster.world_position.transform.position_centimeters = {100.0, 200.0, 300.0};
		Monster.world_position.transform.rotation = {0.0, 90.0, 0.0};
		Monster.attributes.values.push_back({mmo::AttributeType::PhysicalAttack, 30.0, 5.0, 0.0, 35.0});
		Monster.attributes.values.push_back({mmo::AttributeType::Armor, 20.0, 0.0, 0.0, 20.0});
		Monster.resources.push_back({mmo::ResourceType::Health, 100.0, 100.0, 1.0});
		Monster.current_target = MakeEntity(2001, mmo::EntityKind::Player);
		Monster.spawned_at_ms = 1'000;
		Monster.revision = Revision;
		return Monster;
	}

	mmo::skill_event_wire::RuntimeEvent MakeRuntimeCastEvent(const std::uint64_t Sequence)
	{
		using namespace mmo::skill_event_wire;
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::Cast;
		Event.cast_phase = mmo::SkillCastPhase::Completed;
		Event.failure_reason = mmo::SkillCastFailureReason::None;
		Event.occurred_at_ms = 1'000;
		Event.source_entity_id = mmo::EntityId{100};
		Event.source_entity_kind = mmo::EntityKind::Player;
		Event.cast_id = mmo::CastId{500};
		Event.request_id = mmo::RequestId{700};
		Event.skill_id = mmo::SkillId{11001};
		Event.skill_level = 2;
		Event.target.kind = mmo::TargetKind::Entity;
		Event.target.entity = MakeEntity(200, mmo::EntityKind::Monster);
		return Event;
	}

	mmo::skill_event_wire::RuntimeEvent MakeRuntimeDamageEvent(const std::uint64_t Sequence)
	{
		using namespace mmo::skill_event_wire;
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::Damage;
		Event.hit_outcome = HitOutcome::Hit;
		Event.occurred_at_ms = 1'100;
		Event.source_entity_id = mmo::EntityId{100};
		Event.source_entity_kind = mmo::EntityKind::Player;
		Event.target_entity_id = mmo::EntityId{200};
		Event.target_entity_kind = mmo::EntityKind::Monster;
		Event.cast_id = mmo::CastId{500};
		Event.skill_id = mmo::SkillId{11001};
		Event.skill_level = 2;
		Event.attempted_amount = 25.0;
		Event.mitigated_amount = 5.0;
		Event.effective_amount = 20.0;
		Event.value_after = 80.0;
		return Event;
	}

	mmo::skill_event_wire::RuntimeEvent MakeRuntimeHealingEvent(const std::uint64_t Sequence)
	{
		using namespace mmo::skill_event_wire;
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::Healing;
		Event.flag = true;
		Event.occurred_at_ms = 1'200;
		Event.source_entity_id = mmo::EntityId{100};
		Event.source_entity_kind = mmo::EntityKind::Player;
		Event.target_entity_id = mmo::EntityId{200};
		Event.target_entity_kind = mmo::EntityKind::Monster;
		Event.cast_id = mmo::CastId{501};
		Event.skill_id = mmo::SkillId{11104};
		Event.skill_level = 3;
		Event.attempted_amount = 10.0;
		Event.effective_amount = 10.0;
		Event.value_after = 90.0;
		return Event;
	}

	mmo::skill_event_wire::RuntimeEvent MakeRuntimeResourceEvent(const std::uint64_t Sequence)
	{
		using namespace mmo::skill_event_wire;
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::ResourceChanged;
		Event.resource_type = mmo::ResourceType::Energy;
		Event.occurred_at_ms = 1'300;
		Event.source_entity_id = mmo::EntityId{100};
		Event.source_entity_kind = mmo::EntityKind::Player;
		Event.target_entity_id = mmo::EntityId{100};
		Event.target_entity_kind = mmo::EntityKind::Player;
		Event.cast_id = mmo::CastId{500};
		Event.skill_id = mmo::SkillId{11001};
		Event.skill_level = 2;
		Event.effective_amount = -15.0;
		Event.value_after = 75.0;
		return Event;
	}

	mmo::skill_event_wire::RuntimeEvent MakeRuntimeStatusAppliedEvent(
		const std::uint64_t Sequence, const std::uint64_t InstanceId = 9'001)
	{
		using namespace mmo::skill_event_wire;
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::StatusApplied;
		Event.occurred_at_ms = 1'400;
		Event.source_entity_id = mmo::EntityId{100};
		Event.source_entity_kind = mmo::EntityKind::Player;
		Event.target_entity_id = mmo::EntityId{200};
		Event.target_entity_kind = mmo::EntityKind::Monster;
		Event.cast_id = mmo::CastId{502};
		Event.skill_id = mmo::SkillId{11004};
		Event.skill_level = 4;
		Event.status_instance_id = mmo::EffectInstanceId{InstanceId};
		Event.status_effect_id = mmo::StatusEffectId{21'001};
		Event.status_stack_count = 2;
		Event.status_level = 4;
		Event.status_expires_at_ms = 6'400;
		Event.status_next_tick_at_ms = 2'400;
		return Event;
	}

	mmo::skill_event_wire::RuntimeEvent MakeRuntimeStatusRemovedEvent(
		const std::uint64_t Sequence)
	{
		using namespace mmo::skill_event_wire;
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::StatusRemoved;
		Event.status_removal_reason = StatusRemovalReason::Dispelled;
		Event.occurred_at_ms = 1'500;
		Event.target_entity_id = mmo::EntityId{200};
		Event.target_entity_kind = mmo::EntityKind::Monster;
		Event.status_instance_id = mmo::EffectInstanceId{9'001};
		Event.status_effect_id = mmo::StatusEffectId{21'001};
		return Event;
	}

	mmo::skill_event_wire::RuntimeEvent MakeRuntimeTeleportEvent(const std::uint64_t Sequence)
	{
		using namespace mmo::skill_event_wire;
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::Teleport;
		Event.occurred_at_ms = 1'600;
		Event.source_entity_id = mmo::EntityId{100};
		Event.source_entity_kind = mmo::EntityKind::Player;
		Event.cast_id = mmo::CastId{503};
		Event.skill_id = mmo::SkillId{11205};
		Event.skill_level = 1;
		Event.target.kind = mmo::TargetKind::GroundPoint;
		Event.target.position_centimeters = {123.0, -456.0, 78.0};
		return Event;
	}

	mmo::skill_event_wire::RuntimeEventBatch MakeAllRuntimeEventsBatch()
	{
		mmo::skill_event_wire::RuntimeEventBatch Batch;
		Batch.first_sequence = 1;
		Batch.latest_sequence = 7;
		Batch.server_timestamp_ms = 2'000;
		Batch.events = {
			MakeRuntimeCastEvent(1),
			MakeRuntimeDamageEvent(2),
			MakeRuntimeHealingEvent(3),
			MakeRuntimeResourceEvent(4),
			MakeRuntimeStatusAppliedEvent(5),
			MakeRuntimeStatusRemovedEvent(6),
			MakeRuntimeTeleportEvent(7)};
		return Batch;
	}

	mmo::skill_event_wire::RuntimeEventBatch MakeSingleRuntimeEventBatch(
		const mmo::skill_event_wire::RuntimeEvent& Event)
	{
		mmo::skill_event_wire::RuntimeEventBatch Batch;
		Batch.first_sequence = Event.sequence;
		Batch.latest_sequence = Event.sequence;
		Batch.server_timestamp_ms = 2'000;
		Batch.events.push_back(Event);
		return Batch;
	}

	mmo::skill_event_wire::StatusSnapshotEntry MakeRuntimeStatusSnapshot(
		const std::uint64_t InstanceId)
	{
		mmo::skill_event_wire::StatusSnapshotEntry Status;
		Status.status_instance_id = mmo::EffectInstanceId{InstanceId};
		Status.status_effect_id = mmo::StatusEffectId{21'002};
		Status.source_entity_id = mmo::EntityId{100};
		Status.source_entity_kind = mmo::EntityKind::Player;
		Status.target_entity_id = mmo::EntityId{200};
		Status.target_entity_kind = mmo::EntityKind::Monster;
		Status.status_level = 5;
		Status.stack_count = 3;
		Status.applied_at_ms = 2'000;
		Status.expires_at_ms = 8'000;
		Status.next_tick_at_ms = 3'000;
		return Status;
	}

	FMMOClientSkillBook MakeRuntimeV2SkillBook()
	{
		FMMOClientSkillBook Book;
		Book.CharacterId = 42;
		Book.CasterEntityId = 100;
		Book.Revision = 7;
		Book.CooldownRevision = 11;
		Book.GlobalCooldownReadyAtMs = 8'500;
		Book.LearnedSkills.Add({11'001, 2, 500});
		Book.Cooldowns.Add({11'001, 901, 0, 2, 9'000, 6'000});
		return Book;
	}

	mmo::skill_event_wire::v2::RuntimeIdentity MakeRuntimeV2Identity()
	{
		return {9'001, mmo::CharacterId{42}, mmo::WorldInstanceId{501}};
	}

	mmo::skill_event_wire::v2::RuntimeEvent MakeRuntimeV2CooldownEvent(
		const std::uint64_t Sequence,
		const std::uint64_t CasterEntityId = 100,
		const std::uint32_t SkillId = 11'001,
		const std::uint32_t SkillLevel = 2,
		const std::uint16_t AvailableCharges = 0,
		const std::uint16_t MaximumCharges = 2,
		const mmo::TimestampMs ReadyAtMs = 9'000,
		const mmo::TimestampMs NextChargeAtMs = 6'000,
		const mmo::TimestampMs GlobalReadyAtMs = 4'000,
		const mmo::TimestampMs OccurredAtMs = 2'000)
	{
		mmo::skill_event_wire::v2::RuntimeEvent Event;
		Event.base.sequence = Sequence;
		Event.base.type = mmo::skill_event_wire::RuntimeEventType::CooldownChanged;
		Event.base.occurred_at_ms = OccurredAtMs;
		Event.base.source_entity_id = mmo::EntityId{CasterEntityId};
		Event.base.source_entity_kind = mmo::EntityKind::Player;
		Event.base.cast_id = mmo::CastId{700 + Sequence};
		Event.base.skill_id = mmo::SkillId{SkillId};
		Event.base.skill_level = SkillLevel;
		Event.cooldown_group_id = mmo::CooldownGroupId{901};
		Event.available_charges = AvailableCharges;
		Event.maximum_charges = MaximumCharges;
		Event.skill_ready_at_ms = ReadyAtMs;
		Event.next_charge_at_ms = NextChargeAtMs;
		Event.global_ready_at_ms = GlobalReadyAtMs;
		return Event;
	}

	mmo::skill_event_wire::v2::RuntimeEventTransaction MakeRuntimeV2Transaction(
		const std::uint64_t BaseRuntimeRevision,
		std::vector<mmo::skill_event_wire::v2::RuntimeEvent> Events)
	{
		mmo::skill_event_wire::v2::RuntimeEventTransaction Transaction;
		Transaction.identity = MakeRuntimeV2Identity();
		Transaction.base_runtime_revision = BaseRuntimeRevision;
		Transaction.runtime_revision = BaseRuntimeRevision + 1;
		Transaction.first_sequence = Events.front().base.sequence;
		Transaction.latest_sequence = Events.back().base.sequence;
		Transaction.server_timestamp_ms = 10'000;
		Transaction.events = MoveTemp(Events);
		return Transaction;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOCombatMonsterProjectionTest,
	"GameCore.MMO.Combat.MonsterProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOCombatMonsterProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	FString Error;
	TestTrue(TEXT("Monster snapshot applies"), State->ApplyMonsterSnapshot(MakeMonsterSnapshot(), Error));

	FMMOClientMonsterInstance Monster;
	TestTrue(TEXT("Monster is queryable by entity id"), State->FindMonster(5001, Monster));
	TestEqual(TEXT("Monster definition is retained"), Monster.DefinitionId, static_cast<int64>(401));
	TestEqual(TEXT("Monster health resource is retained"), Monster.Resources[0].Current, 100.0);

	mmo::DamageEvent Damage;
	Damage.event_sequence = 1;
	Damage.result.cast_id = mmo::CastId{7001};
	Damage.result.skill_id = mmo::SkillId{101};
	Damage.result.source = MakeEntity(2001, mmo::EntityKind::Player);
	Damage.result.target = MakeEntity(5001, mmo::EntityKind::Monster);
	Damage.result.damage_type = mmo::DamageType::Physical;
	Damage.result.hit_outcome = mmo::HitOutcome::Critical;
	Damage.result.attempted_amount = 40.0;
	Damage.result.mitigated_amount = 10.0;
	Damage.result.effective_amount = 30.0;
	Damage.result.target_health_after = 70.0;
	Damage.result.occurred_at_ms = 2'000;
	TestTrue(TEXT("Damage event applies"), State->ApplyDamageEvent(Damage, Error));
	TestTrue(TEXT("Monster remains queryable after damage"), State->FindMonster(5001, Monster));
	TestEqual(TEXT("Damage event projects authoritative health"), Monster.Resources[0].Current, 70.0);
	TestFalse(TEXT("Duplicate event sequence is rejected"), State->ApplyDamageEvent(Damage, Error));
	TestEqual(TEXT("Rejected duplicate does not advance sequence"), State->GetLastEventSequence(), static_cast<int64>(1));

	mmo::HealingEvent Healing;
	Healing.event_sequence = 2;
	Healing.result.cast_id = mmo::CastId{7002};
	Healing.result.skill_id = mmo::SkillId{102};
	Healing.result.source = MakeEntity(2001, mmo::EntityKind::Player);
	Healing.result.target = MakeEntity(5001, mmo::EntityKind::Monster);
	Healing.result.attempted_amount = 10.0;
	Healing.result.effective_amount = 10.0;
	Healing.result.target_health_after = 80.0;
	Healing.result.occurred_at_ms = 2'100;
	TestTrue(TEXT("Healing event applies"), State->ApplyHealingEvent(Healing, Error));
	TestTrue(TEXT("Monster remains queryable after healing"), State->FindMonster(5001, Monster));
	TestEqual(TEXT("Healing event projects authoritative health"), Monster.Resources[0].Current, 80.0);

	mmo::MonsterInstanceState Regressed = MakeMonsterSnapshot(0);
	TestFalse(TEXT("Regressed monster snapshot is rejected"), State->ApplyMonsterSnapshot(Regressed, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOCombatStatusThreatTest,
	"GameCore.MMO.Combat.StatusAndThreat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOCombatStatusThreatTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	FString Error;

	mmo::StatusEffectAppliedEvent Applied;
	Applied.event_sequence = 3;
	Applied.instance.instance_id = mmo::EffectInstanceId{9001};
	Applied.instance.effect_id = mmo::StatusEffectId{601};
	Applied.instance.source = MakeEntity(2001, mmo::EntityKind::Player);
	Applied.instance.target = MakeEntity(5001, mmo::EntityKind::Monster);
	Applied.instance.stack_count = 2;
	Applied.instance.lifecycle = mmo::StatusEffectLifecycle::Active;
	Applied.instance.applied_at_ms = 3'000;
	Applied.instance.expires_at_ms = 8'000;
	TestTrue(TEXT("Status application event applies"), State->ApplyStatusEffectApplied(Applied, Error));

	FMMOClientStatusEffect Effect;
	TestTrue(TEXT("Applied status is queryable"), State->FindStatusEffect(9001, Effect));
	TestEqual(TEXT("Status stack count is retained"), Effect.StackCount, 2);

	mmo::StatusEffectRemovedEvent Removed;
	Removed.event_sequence = 4;
	Removed.instance_id = mmo::EffectInstanceId{9001};
	Removed.effect_id = mmo::StatusEffectId{601};
	Removed.target = MakeEntity(5001, mmo::EntityKind::Monster);
	Removed.reason = mmo::StatusEffectRemovalReason::Dispelled;
	Removed.occurred_at_ms = 4'000;
	TestTrue(TEXT("Status removal event applies"), State->ApplyStatusEffectRemoved(Removed, Error));
	TestFalse(TEXT("Removed status is no longer queryable"), State->FindStatusEffect(9001, Effect));

	mmo::ThreatTableState Table;
	Table.owner = MakeEntity(5001, mmo::EntityKind::Monster);
	Table.current_target = MakeEntity(2001, mmo::EntityKind::Player);
	Table.entries.push_back({MakeEntity(2001, mmo::EntityKind::Player), 25.0, 4'100});
	Table.revision = 1;
	TestTrue(TEXT("Threat table snapshot applies"), State->ApplyThreatTable(Table, Error));

	mmo::ThreatChangedEvent Threat;
	Threat.event_sequence = 5;
	Threat.owner = Table.owner;
	Threat.source = Table.current_target;
	Threat.delta = 7.0;
	Threat.total = 32.0;
	Threat.occurred_at_ms = 4'200;
	TestTrue(TEXT("Threat event applies"), State->ApplyThreatChanged(Threat, Error));

	FMMOClientThreatTable ClientTable;
	TestTrue(TEXT("Threat table is queryable"), State->FindThreatTable(5001, ClientTable));
	TestEqual(TEXT("Threat total is updated"), ClientTable.Entries[0].Threat, 32.0);

	mmo::HealingEvent Invalid;
	Invalid.event_sequence = 6;
	Invalid.result.source = MakeEntity(2001, mmo::EntityKind::Player);
	Invalid.result.target = MakeEntity(5001, mmo::EntityKind::Monster);
	Invalid.result.attempted_amount = -1.0;
	TestFalse(TEXT("Invalid event is rejected"), State->ApplyHealingEvent(Invalid, Error));
	TestEqual(TEXT("Invalid event does not consume its sequence"), State->GetLastEventSequence(), static_cast<int64>(5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillCastProjectionTest,
	"GameCore.MMO.Combat.SkillCastProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillCastProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	FString Error;

	mmo::SkillCastEvent CastEvent;
	CastEvent.event_sequence = 1;
	CastEvent.instance.cast_id = mmo::CastId{7101};
	CastEvent.instance.request_id = mmo::RequestId{8101};
	CastEvent.instance.caster = MakeEntity(2001, mmo::EntityKind::Player);
	CastEvent.instance.skill_id = mmo::SkillId{101};
	CastEvent.instance.skill_level = 3;
	CastEvent.instance.target.kind = mmo::TargetKind::Entity;
	CastEvent.instance.target.entity = MakeEntity(5001, mmo::EntityKind::Monster);
	CastEvent.instance.phase = mmo::SkillCastPhase::Casting;
	CastEvent.instance.started_at_ms = 10'000;
	CastEvent.instance.completes_at_ms = 12'000;
	CastEvent.end_reason = mmo::SkillCastFailureReason::None;
	CastEvent.occurred_at_ms = 10'000;
	TestTrue(TEXT("Casting event applies"), State->ApplySkillCastEvent(CastEvent, Error));

	FMMOClientSkillCastState Cast;
	TestTrue(TEXT("Cast is queryable by id"), State->FindSkillCast(7101, Cast));
	TestEqual(TEXT("Cast target is retained"), Cast.Target.Entity.EntityId, static_cast<int64>(5001));
	TestTrue(TEXT("Latest cast is queryable by caster"),
		State->FindLatestSkillCastForCaster(2001, Cast));

	CastEvent.event_sequence = 2;
	CastEvent.instance.phase = mmo::SkillCastPhase::Completed;
	CastEvent.occurred_at_ms = 12'000;
	TestTrue(TEXT("Completed cast event updates existing cast"),
		State->ApplySkillCastEvent(CastEvent, Error));
	TestTrue(TEXT("Completed cast remains queryable for UI result feedback"),
		State->FindSkillCast(7101, Cast));
	TestEqual(TEXT("Final phase is retained"), Cast.Phase, EMMOClientSkillCastPhase::Completed);

	mmo::SkillCastEvent InvalidDirection = CastEvent;
	InvalidDirection.event_sequence = 3;
	InvalidDirection.instance.cast_id = mmo::CastId{7102};
	InvalidDirection.instance.target.kind = mmo::TargetKind::Direction;
	InvalidDirection.instance.target.entity = {};
	InvalidDirection.instance.target.direction = {};
	InvalidDirection.instance.phase = mmo::SkillCastPhase::Casting;
	TestFalse(TEXT("Zero direction target is rejected"),
		State->ApplySkillCastEvent(InvalidDirection, Error));
	TestEqual(TEXT("Invalid cast does not consume event sequence"),
		State->GetLastEventSequence(), static_cast<int64>(2));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMORuntimeEventBatchProjectionTest,
	"GameCore.MMO.Combat.RuntimeEventBatchProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMORuntimeEventBatchProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	FString Error;
	const mmo::skill_event_wire::RuntimeEventBatch Batch = MakeAllRuntimeEventsBatch();
	TestEqual(TEXT("Continuous event batch applies atomically"),
		State->ApplyRuntimeEventBatch(Batch, Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	TestEqual(TEXT("Whole batch advances the authoritative sequence"),
		State->GetLastEventSequence(), static_cast<int64>(7));

	FMMOClientSkillCastState Cast;
	TestTrue(TEXT("Runtime cast maps to the existing cast projection"),
		State->FindSkillCast(500, Cast));
	TestEqual(TEXT("Runtime cast phase is retained"), Cast.Phase,
		EMMOClientSkillCastPhase::Completed);
	FMMOClientRuntimeResourceState Resource;
	TestTrue(TEXT("Runtime resource event has an explicit view"),
		State->FindRuntimeResourceState(100, EMMOClientResourceType::Energy, Resource));
	TestEqual(TEXT("Runtime resource value is authoritative"), Resource.ValueAfter, 75.0);
	FMMOClientRuntimeResourceState Health;
	TestTrue(TEXT("Damage and healing expose authoritative health projection"),
		State->FindRuntimeResourceState(200, EMMOClientResourceType::Health, Health));
	TestEqual(TEXT("Latest health value is absolute"), Health.ValueAfter, 90.0);
	TestEqual(TEXT("Latest health projection keeps its event sequence"),
		Health.EventSequence, static_cast<int64>(3));
	FMMOClientRuntimeTeleportView Teleport;
	TestTrue(TEXT("Runtime teleport is observed without moving an actor"),
		State->FindLatestRuntimeTeleport(100, Teleport));
	TestEqual(TEXT("Runtime teleport destination is retained"),
		Teleport.Destination.Y, -456.0);
	TestEqual(TEXT("Mapped feed contains cast, damage, healing and status events"),
		State->GetCombatFeed().Num(), 5);

	TestEqual(TEXT("Old duplicate batch is ignored"),
		State->ApplyRuntimeEventBatch(Batch, Error),
		EMMORuntimeEventBatchApplyResult::IgnoredOld);
	TestEqual(TEXT("Duplicate batch does not advance sequence"),
		State->GetLastEventSequence(), static_cast<int64>(7));

	mmo::skill_event_wire::RuntimeEvent Valid = MakeRuntimeResourceEvent(8);
	mmo::skill_event_wire::RuntimeEvent Invalid = MakeRuntimeResourceEvent(9);
	Invalid.cast_id = mmo::CastId{MAX_uint64};
	mmo::skill_event_wire::RuntimeEventBatch InvalidBatch;
	InvalidBatch.first_sequence = 8;
	InvalidBatch.latest_sequence = 9;
	InvalidBatch.server_timestamp_ms = 2'000;
	InvalidBatch.events = {Valid, Invalid};
	TestEqual(TEXT("Any unmappable event rejects the whole batch"),
		State->ApplyRuntimeEventBatch(InvalidBatch, Error),
		EMMORuntimeEventBatchApplyResult::Invalid);
	TestEqual(TEXT("Atomic rejection keeps the old sequence"),
		State->GetLastEventSequence(), static_cast<int64>(7));
	TestTrue(TEXT("Atomic rejection keeps the old resource projection"),
		State->FindRuntimeResourceState(100, EMMOClientResourceType::Energy, Resource));
	TestEqual(TEXT("Atomic rejection leaves no first-event mutation"),
		Resource.EventSequence, static_cast<int64>(4));
	TestTrue(TEXT("Atomic rejection keeps the health projection"),
		State->FindRuntimeResourceState(200, EMMOClientResourceType::Health, Health));
	TestEqual(TEXT("Atomic rejection cannot overwrite health"),
		Health.EventSequence, static_cast<int64>(3));

	State->ClearAuthoritativeCombatState();
	TestEqual(TEXT("A new world session resets the runtime sequence"),
		State->GetLastEventSequence(), static_cast<int64>(0));
	TestEqual(TEXT("A new world session accepts sequence one again"),
		State->ApplyRuntimeEventBatch(
			MakeSingleRuntimeEventBatch(MakeRuntimeResourceEvent(1)), Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMORuntimeRecoveryLifecycleTest,
	"GameCore.MMO.Combat.RuntimeRecoveryLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMORuntimeRecoveryLifecycleTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	FString Error;
	TestEqual(TEXT("Initial event establishes sequence one"),
		State->ApplyRuntimeEventBatch(
			MakeSingleRuntimeEventBatch(MakeRuntimeResourceEvent(1)), Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	TestEqual(TEXT("Sequence gap requests recovery instead of partial application"),
		State->ApplyRuntimeEventBatch(
			MakeSingleRuntimeEventBatch(MakeRuntimeResourceEvent(3)), Error),
		EMMORuntimeEventBatchApplyResult::NeedsRecovery);
	TestEqual(TEXT("Gap does not move the sequence"),
		State->GetLastEventSequence(), static_cast<int64>(1));
	TestTrue(TEXT("First recovery request becomes pending"),
		State->BeginRuntimeRecovery(mmo::RequestId{8001}, 10.0, Error));
	TestFalse(TEXT("Only one recovery request can be pending"),
		State->BeginRuntimeRecovery(mmo::RequestId{8002}, 11.0, Error));
	TestFalse(TEXT("Recovery is retained before its deadline"),
		State->ExpireRuntimeRecovery(9.0));
	TestTrue(TEXT("Recovery timeout clears the pending request"),
		State->ExpireRuntimeRecovery(10.0));
	TestFalse(TEXT("No recovery remains after timeout"),
		State->HasPendingRuntimeRecovery());
	TestTrue(TEXT("Recovery can be started again after timeout"),
		State->BeginRuntimeRecovery(mmo::RequestId{8003}, 20.0, Error));
	State->CancelRuntimeRecovery();
	TestFalse(TEXT("Disconnect cleanup cancels pending recovery"),
		State->HasPendingRuntimeRecovery());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMORuntimeRecoverySnapshotTest,
	"GameCore.MMO.Combat.RuntimeRecoverySnapshot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMORuntimeRecoverySnapshotTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo::skill_event_wire;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	FString Error;
	TestEqual(TEXT("Initial active status applies"),
		State->ApplyRuntimeEventBatch(
			MakeSingleRuntimeEventBatch(MakeRuntimeStatusAppliedEvent(1)), Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	TestTrue(TEXT("Recovery request starts"),
		State->BeginRuntimeRecovery(mmo::RequestId{9001}, 10.0, Error));

	RecoverySnapshot WrongCorrelation;
	WrongCorrelation.code = RecoveryResultCode::Success;
	WrongCorrelation.request_id = mmo::RequestId{9002};
	WrongCorrelation.baseline_sequence = 1;
	WrongCorrelation.latest_sequence = 5;
	WrongCorrelation.server_timestamp_ms = 4'000;
	WrongCorrelation.remaining_skill_energy = 70;
	WrongCorrelation.statuses.push_back(MakeRuntimeStatusSnapshot(9'002));
	FMMOClientRuntimeRecoveryApplied Applied;
	TestFalse(TEXT("Wrong recovery correlation is rejected"),
		State->ApplyRuntimeRecoverySnapshot(WrongCorrelation, Applied, Error));
	TestTrue(TEXT("Wrong correlation cannot consume the real pending request"),
		State->HasPendingRuntimeRecovery());
	TestEqual(TEXT("Wrong correlation cannot advance state"),
		State->GetLastEventSequence(), static_cast<int64>(1));

	RecoverySnapshot SequenceAhead;
	SequenceAhead.code = RecoveryResultCode::SequenceAhead;
	SequenceAhead.request_id = mmo::RequestId{9001};
	TestFalse(TEXT("Sequence-ahead response is not applied"),
		State->ApplyRuntimeRecoverySnapshot(SequenceAhead, Applied, Error));
	TestFalse(TEXT("Correlated error response resolves the pending request"),
		State->HasPendingRuntimeRecovery());
	TestEqual(TEXT("Sequence-ahead response cannot mutate state"),
		State->GetLastEventSequence(), static_cast<int64>(1));

	TestTrue(TEXT("Second recovery request starts"),
		State->BeginRuntimeRecovery(mmo::RequestId{9003}, 20.0, Error));
	RecoverySnapshot Success = WrongCorrelation;
	Success.request_id = mmo::RequestId{9003};
	Success.remaining_skill_energy = 77;
	TestFalse(TEXT("Incomplete v1 recovery cannot skip a non-empty stream"),
		State->ApplyRuntimeRecoverySnapshot(Success, Applied, Error));
	TestEqual(TEXT("Incomplete recovery reports its explicit schema gate"),
		Error, FString(TEXT("runtime_recovery_v1_snapshot_incomplete")));
	TestFalse(TEXT("Rejected incomplete snapshot resolves the pending request"),
		State->HasPendingRuntimeRecovery());
	TestEqual(TEXT("Incomplete recovery cannot advance the sequence"),
		State->GetLastEventSequence(), static_cast<int64>(1));
	FMMOClientStatusEffect Status;
	TestTrue(TEXT("Incomplete recovery cannot replace existing statuses"),
		State->FindStatusEffect(9'001, Status));
	TestFalse(TEXT("Incomplete recovery cannot install replacement statuses"),
		State->FindStatusEffect(9'002, Status));

	UMMOCombatStateSubsystem* FreshState = MakeCombatStateSubsystem();
	TestTrue(TEXT("Pre-stream recovery request starts"),
		FreshState->BeginRuntimeRecovery(mmo::RequestId{9004}, 30.0, Error));
	RecoverySnapshot PreStream;
	PreStream.code = RecoveryResultCode::Success;
	PreStream.request_id = mmo::RequestId{9004};
	PreStream.server_timestamp_ms = 4'000;
	PreStream.remaining_skill_energy = 77;
	PreStream.statuses.push_back(MakeRuntimeStatusSnapshot(9'002));
	TestTrue(TEXT("A zero-sequence v1 snapshot applies atomically"),
		FreshState->ApplyRuntimeRecoverySnapshot(PreStream, Applied, Error));
	TestEqual(TEXT("Pre-stream recovery returns authoritative skill energy"),
		Applied.RemainingSkillEnergy, 77);
	TestEqual(TEXT("Pre-stream recovery keeps sequence zero"),
		FreshState->GetLastEventSequence(), static_cast<int64>(0));
	TestTrue(TEXT("Pre-stream recovery installs replacement active status"),
		FreshState->FindStatusEffect(9'002, Status));
	int32 StatusLevel = 0;
	TestTrue(TEXT("Recovery retains status level metadata"),
		FreshState->FindRuntimeStatusLevel(9'002, StatusLevel));
	TestEqual(TEXT("Recovery status level is retained"), StatusLevel, 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMORuntimeV2FirstTransactionTest,
	"GameCore.MMO.Combat.RuntimeV2.FirstTransactionAtomicProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMORuntimeV2FirstTransactionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	FMMOClientSkillBook Book = MakeRuntimeV2SkillBook();
	const int64 OriginalBookRevision = Book.Revision;
	const int64 OriginalCooldownRevision = Book.CooldownRevision;
	const int64 OriginalReadyAtMs = Book.Cooldowns[0].ReadyAtMs;
	FString Error;
	TestTrue(TEXT("Schema-v2 baseline starts at revision one"),
		State->EstablishRuntimeV2Baseline(MakeRuntimeV2Identity(), 1, Error));
	auto ReboundIdentity = MakeRuntimeV2Identity();
	++ReboundIdentity.session_id;
	TestFalse(TEXT("An active baseline cannot be rebound to another identity"),
		State->EstablishRuntimeV2Baseline(ReboundIdentity, 1, Error));
	TestTrue(TEXT("A v1 recovery request can be correlated before dispatch"),
		State->BeginRuntimeRecovery(mmo::RequestId{7'001}, 10.0, Error));
	mmo::skill_event_wire::RecoverySnapshot MixedRecovery;
	MixedRecovery.code = mmo::skill_event_wire::RecoveryResultCode::Success;
	MixedRecovery.request_id = mmo::RequestId{7'001};
	MixedRecovery.server_timestamp_ms = 1'000;
	MixedRecovery.remaining_skill_energy = 50;
	FMMOClientRuntimeRecoveryApplied MixedApplied;
	TestFalse(TEXT("A v1 recovery snapshot cannot overwrite a V2 baseline"),
		State->ApplyRuntimeRecoverySnapshot(
			MixedRecovery, MixedApplied, Error));
	TestEqual(TEXT("Mixed recovery has a stable rejection"),
		Error, FString(TEXT("runtime_recovery_schema_mixed")));
	TestEqual(TEXT("Mixed recovery leaves the V2 baseline revision intact"),
		State->GetLastRuntimeRevision(), static_cast<uint64>(1));
	TestEqual(TEXT("Mixed recovery leaves the V2 sequence intact"),
		State->GetLastEventSequence(), static_cast<int64>(0));

	mmo::skill_event_wire::v2::RuntimeEvent Damage;
	Damage.base = MakeRuntimeDamageEvent(1);
	auto Transaction = MakeRuntimeV2Transaction(
		1, {Damage, MakeRuntimeV2CooldownEvent(2)});
	TestEqual(TEXT("First schema-v2 transaction commits all projections"),
		State->ApplyRuntimeEventTransactionV2(Transaction, Book, Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	TestEqual(TEXT("First transaction advances its dense event cursor"),
		State->GetLastEventSequence(), static_cast<int64>(2));
	TestEqual(TEXT("First transaction advances the runtime revision once"),
		State->GetLastRuntimeRevision(), static_cast<uint64>(2));

	FMMOClientRuntimeResourceState Health;
	TestTrue(TEXT("Damage commits in the same transaction"),
		State->FindRuntimeResourceState(200, EMMOClientResourceType::Health, Health));
	TestEqual(TEXT("Damage keeps the authoritative value-after"),
		Health.ValueAfter, 80.0);
	FMMOClientRuntimeSkillCooldownState Cooldown;
	TestTrue(TEXT("Cooldown commits in the same transaction"),
		State->FindRuntimeSkillCooldownState(11'001, Cooldown));
	TestEqual(TEXT("Runtime cooldown keeps exact available charges"),
		Cooldown.AvailableCharges, 0);
	TestEqual(TEXT("Runtime cooldown keeps the transaction server timestamp"),
		Cooldown.ServerTimestampMs, static_cast<int64>(10'000));
	TestEqual(TEXT("Runtime projection cannot change skill-book revision"),
		Book.Revision, OriginalBookRevision);
	TestEqual(TEXT("Runtime projection cannot change cooldown revision"),
		Book.CooldownRevision, OriginalCooldownRevision);
	TestEqual(TEXT("Runtime projection cannot overwrite snapshot cooldowns"),
		Book.Cooldowns[0].ReadyAtMs, OriginalReadyAtMs);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMORuntimeV2GapAndAtomicRejectionTest,
	"GameCore.MMO.Combat.RuntimeV2.GapsAndAtomicRejection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMORuntimeV2GapAndAtomicRejectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FMMOClientSkillBook Book = MakeRuntimeV2SkillBook();
	FString Error;

	UMMOCombatStateSubsystem* RevisionState = MakeCombatStateSubsystem();
	TestTrue(TEXT("Revision-gap test establishes baseline"),
		RevisionState->EstablishRuntimeV2Baseline(
			MakeRuntimeV2Identity(), 1, Error));
	auto RevisionGap = MakeRuntimeV2Transaction(
		2, {MakeRuntimeV2CooldownEvent(1)});
	TestEqual(TEXT("Runtime revision gaps request recovery"),
		RevisionState->ApplyRuntimeEventTransactionV2(RevisionGap, Book, Error),
		EMMORuntimeEventBatchApplyResult::NeedsRecovery);
	TestEqual(TEXT("Revision gap cannot advance the revision"),
		RevisionState->GetLastRuntimeRevision(), static_cast<uint64>(1));
	TestEqual(TEXT("Revision gap cannot advance the sequence"),
		RevisionState->GetLastEventSequence(), static_cast<int64>(0));

	UMMOCombatStateSubsystem* SequenceState = MakeCombatStateSubsystem();
	TestTrue(TEXT("Sequence-gap test establishes baseline"),
		SequenceState->EstablishRuntimeV2Baseline(
			MakeRuntimeV2Identity(), 1, Error));
	auto SequenceGap = MakeRuntimeV2Transaction(
		1, {MakeRuntimeV2CooldownEvent(2)});
	TestEqual(TEXT("Event sequence gaps request recovery"),
		SequenceState->ApplyRuntimeEventTransactionV2(SequenceGap, Book, Error),
		EMMORuntimeEventBatchApplyResult::NeedsRecovery);
	TestEqual(TEXT("Sequence gap keeps the baseline cursor"),
		SequenceState->GetLastEventSequence(), static_cast<int64>(0));

	UMMOCombatStateSubsystem* DenseState = MakeCombatStateSubsystem();
	TestTrue(TEXT("Dense-sequence test establishes baseline"),
		DenseState->EstablishRuntimeV2Baseline(
			MakeRuntimeV2Identity(), 1, Error));
	mmo::skill_event_wire::v2::RuntimeEvent Damage;
	Damage.base = MakeRuntimeDamageEvent(1);
	auto NonDense = MakeRuntimeV2Transaction(
		1, {Damage, MakeRuntimeV2CooldownEvent(3)});
	TestEqual(TEXT("Non-dense assembled transaction is invalid"),
		DenseState->ApplyRuntimeEventTransactionV2(NonDense, Book, Error),
		EMMORuntimeEventBatchApplyResult::Invalid);

	UMMOCombatStateSubsystem* AtomicState = MakeCombatStateSubsystem();
	TestTrue(TEXT("Atomic-rejection test establishes baseline"),
		AtomicState->EstablishRuntimeV2Baseline(
			MakeRuntimeV2Identity(), 1, Error));
	auto InvalidCooldown = MakeRuntimeV2CooldownEvent(2);
	InvalidCooldown.maximum_charges = 0;
	auto InvalidTransaction = MakeRuntimeV2Transaction(1, {Damage, InvalidCooldown});
	TestEqual(TEXT("Invalid cooldown rejects the whole transaction"),
		AtomicState->ApplyRuntimeEventTransactionV2(InvalidTransaction, Book, Error),
		EMMORuntimeEventBatchApplyResult::Invalid);
	FMMOClientRuntimeResourceState Health;
	TestFalse(TEXT("Rejected cooldown transaction cannot commit earlier damage"),
		AtomicState->FindRuntimeResourceState(
			200, EMMOClientResourceType::Health, Health));
	FMMOClientRuntimeSkillCooldownState Cooldown;
	TestFalse(TEXT("Rejected cooldown transaction cannot create an overlay"),
		AtomicState->FindRuntimeSkillCooldownState(11'001, Cooldown));
	TestEqual(TEXT("Rejected transaction keeps the sequence at zero"),
		AtomicState->GetLastEventSequence(), static_cast<int64>(0));
	TestEqual(TEXT("Rejected transaction keeps the baseline revision"),
		AtomicState->GetLastRuntimeRevision(), static_cast<uint64>(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMORuntimeV2CooldownReplacementTest,
	"GameCore.MMO.Combat.RuntimeV2.CooldownReplacementAndIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMORuntimeV2CooldownReplacementTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FMMOClientSkillBook Book = MakeRuntimeV2SkillBook();
	FString Error;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	TestTrue(TEXT("Replacement test establishes baseline"),
		State->EstablishRuntimeV2Baseline(MakeRuntimeV2Identity(), 1, Error));
	TestEqual(TEXT("Initial cooldown applies"),
		State->ApplyRuntimeEventTransactionV2(
			MakeRuntimeV2Transaction(1, {MakeRuntimeV2CooldownEvent(1)}),
			Book, Error),
		EMMORuntimeEventBatchApplyResult::Applied);

	auto RecoveringCharge = MakeRuntimeV2CooldownEvent(
		2, 100, 11'001, 2, 1, 2, 7'000, 5'000, 3'000, 3'000);
	TestEqual(TEXT("Authoritative cooldown replacement applies"),
		State->ApplyRuntimeEventTransactionV2(
			MakeRuntimeV2Transaction(2, {RecoveringCharge}), Book, Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	FMMOClientRuntimeSkillCooldownState Cooldown;
	TestTrue(TEXT("Replaced cooldown remains queryable"),
		State->FindRuntimeSkillCooldownState(11'001, Cooldown));
	TestEqual(TEXT("Charge recovery replaces rather than maximizes"),
		Cooldown.AvailableCharges, 1);
	TestEqual(TEXT("Ready time may decrease authoritatively"),
		Cooldown.ReadyAtMs, static_cast<int64>(7'000));
	TestEqual(TEXT("Next-charge time may decrease authoritatively"),
		Cooldown.NextChargeAtMs, static_cast<int64>(5'000));

	auto FullyRecovered = MakeRuntimeV2CooldownEvent(
		3, 100, 11'001, 2, 2, 2, 0, 0, 0, 4'000);
	TestEqual(TEXT("Full charge recovery applies exact zero ready times"),
		State->ApplyRuntimeEventTransactionV2(
			MakeRuntimeV2Transaction(3, {FullyRecovered}), Book, Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	TestTrue(TEXT("Fully recovered cooldown remains queryable"),
		State->FindRuntimeSkillCooldownState(11'001, Cooldown));
	TestEqual(TEXT("All charges are restored"), Cooldown.AvailableCharges, 2);
	TestEqual(TEXT("Ready time is replaced with zero"),
		Cooldown.ReadyAtMs, static_cast<int64>(0));
	TestEqual(TEXT("Next-charge time is replaced with zero"),
		Cooldown.NextChargeAtMs, static_cast<int64>(0));

	UMMOCombatStateSubsystem* IdentityState = MakeCombatStateSubsystem();
	TestTrue(TEXT("Identity test establishes baseline"),
		IdentityState->EstablishRuntimeV2Baseline(
			MakeRuntimeV2Identity(), 1, Error));
	auto WrongSession = MakeRuntimeV2Transaction(
		1, {MakeRuntimeV2CooldownEvent(1)});
	++WrongSession.identity.session_id;
	TestEqual(TEXT("An old runtime session requests recovery"),
		IdentityState->ApplyRuntimeEventTransactionV2(
			WrongSession, Book, Error),
		EMMORuntimeEventBatchApplyResult::NeedsRecovery);
	auto WrongWorld = MakeRuntimeV2Transaction(
		1, {MakeRuntimeV2CooldownEvent(1)});
	++WrongWorld.identity.world_instance_id.value;
	TestEqual(TEXT("An old world instance requests recovery"),
		IdentityState->ApplyRuntimeEventTransactionV2(
			WrongWorld, Book, Error),
		EMMORuntimeEventBatchApplyResult::NeedsRecovery);
	auto WrongCharacter = MakeRuntimeV2Transaction(
		1, {MakeRuntimeV2CooldownEvent(1)});
	++WrongCharacter.identity.character_id.value;
	TestEqual(TEXT("An old character identity requests recovery"),
		IdentityState->ApplyRuntimeEventTransactionV2(
			WrongCharacter, Book, Error),
		EMMORuntimeEventBatchApplyResult::NeedsRecovery);
	TestEqual(TEXT("Wrong caster is rejected"),
		IdentityState->ApplyRuntimeEventTransactionV2(
			MakeRuntimeV2Transaction(
				1, {MakeRuntimeV2CooldownEvent(1, 101)}), Book, Error),
		EMMORuntimeEventBatchApplyResult::Invalid);
	TestEqual(TEXT("Unlearned skill is rejected"),
		IdentityState->ApplyRuntimeEventTransactionV2(
			MakeRuntimeV2Transaction(
				1, {MakeRuntimeV2CooldownEvent(1, 100, 12'001, 1)}), Book, Error),
		EMMORuntimeEventBatchApplyResult::Invalid);
	TestEqual(TEXT("Wrong learned-skill level is rejected"),
		IdentityState->ApplyRuntimeEventTransactionV2(
			MakeRuntimeV2Transaction(
				1, {MakeRuntimeV2CooldownEvent(1, 100, 11'001, 3)}), Book, Error),
		EMMORuntimeEventBatchApplyResult::Invalid);
	TestEqual(TEXT("Identity failures keep the baseline revision"),
		IdentityState->GetLastRuntimeRevision(), static_cast<uint64>(1));
	TestEqual(TEXT("Identity failures keep the sequence at zero"),
		IdentityState->GetLastEventSequence(), static_cast<int64>(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMORuntimeV2ClearTest,
	"GameCore.MMO.Combat.RuntimeV2.Clear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMORuntimeV2ClearTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCombatStateSubsystem* State = MakeCombatStateSubsystem();
	const FMMOClientSkillBook Book = MakeRuntimeV2SkillBook();
	FString Error;
	TestTrue(TEXT("Clear test establishes baseline"),
		State->EstablishRuntimeV2Baseline(MakeRuntimeV2Identity(), 1, Error));
	TestEqual(TEXT("Clear test installs a cooldown"),
		State->ApplyRuntimeEventTransactionV2(
			MakeRuntimeV2Transaction(1, {MakeRuntimeV2CooldownEvent(1)}),
			Book, Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	State->ClearAuthoritativeCombatState();
	TestEqual(TEXT("Clear resets the event sequence"),
		State->GetLastEventSequence(), static_cast<int64>(0));
	TestEqual(TEXT("Clear resets the schema-v2 revision cursor"),
		State->GetLastRuntimeRevision(), static_cast<uint64>(0));
	FMMOClientRuntimeSkillCooldownState Cooldown;
	TestFalse(TEXT("Clear removes the runtime cooldown overlay"),
		State->FindRuntimeSkillCooldownState(11'001, Cooldown));
	auto NewIdentity = MakeRuntimeV2Identity();
	++NewIdentity.session_id;
	++NewIdentity.world_instance_id.value;
	TestTrue(TEXT("Clear permits a fresh schema-v2 baseline"),
		State->EstablishRuntimeV2Baseline(NewIdentity, 1, Error));
	auto FreshTransaction = MakeRuntimeV2Transaction(
		1, {MakeRuntimeV2CooldownEvent(1)});
	FreshTransaction.identity = NewIdentity;
	TestEqual(TEXT("Fresh session accepts sequence one again"),
		State->ApplyRuntimeEventTransactionV2(
			FreshTransaction, Book, Error),
		EMMORuntimeEventBatchApplyResult::Applied);
	return true;
}

#endif
