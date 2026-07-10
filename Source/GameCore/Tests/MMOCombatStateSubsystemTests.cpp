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

#endif
