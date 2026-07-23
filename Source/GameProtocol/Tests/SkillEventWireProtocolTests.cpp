#include "MMO/Domain/SkillEventWireProtocol.h"

#include "Misc/AutomationTest.h"

#include <limits>
#include <vector>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	using namespace mmo;
	using namespace mmo::skill_event_wire;

	RuntimeEvent MakeCastEvent(const std::uint64_t Sequence)
	{
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::Cast;
		Event.cast_phase = SkillCastPhase::Completed;
		Event.failure_reason = SkillCastFailureReason::None;
		Event.occurred_at_ms = 1'000;
		Event.source_entity_id = EntityId{100};
		Event.source_entity_kind = EntityKind::Player;
		Event.cast_id = CastId{500};
		Event.request_id = RequestId{700};
		Event.skill_id = SkillId{11001};
		Event.skill_level = 2;
		Event.target.kind = TargetKind::Entity;
		Event.target.entity = {EntityId{200}, EntityKind::Monster};
		return Event;
	}

	RuntimeEvent MakeDamageEvent(const std::uint64_t Sequence)
	{
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::Damage;
		Event.damage_type = DamageType::Physical;
		Event.hit_outcome = HitOutcome::Hit;
		Event.occurred_at_ms = 1'100;
		Event.source_entity_id = EntityId{100};
		Event.source_entity_kind = EntityKind::Player;
		Event.target_entity_id = EntityId{200};
		Event.target_entity_kind = EntityKind::Monster;
		Event.cast_id = CastId{500};
		Event.skill_id = SkillId{11001};
		Event.skill_level = 2;
		Event.attempted_amount = 125.5;
		Event.mitigated_amount = 20.0;
		Event.absorbed_amount = 5.0;
		Event.effective_amount = 100.5;
		Event.value_after = 399.5;
		return Event;
	}

	RuntimeEvent MakeHealingEvent(const std::uint64_t Sequence)
	{
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::Healing;
		Event.flag = true;
		Event.occurred_at_ms = 1'200;
		Event.source_entity_id = EntityId{100};
		Event.source_entity_kind = EntityKind::Player;
		Event.target_entity_id = EntityId{101};
		Event.target_entity_kind = EntityKind::Player;
		Event.cast_id = CastId{501};
		Event.skill_id = SkillId{11104};
		Event.skill_level = 3;
		Event.attempted_amount = 80.0;
		Event.effective_amount = 65.0;
		Event.overheal_amount = 15.0;
		Event.value_after = 900.0;
		return Event;
	}

	RuntimeEvent MakeResourceEvent(const std::uint64_t Sequence)
	{
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::ResourceChanged;
		Event.resource_type = ResourceType::Energy;
		Event.occurred_at_ms = 1'300;
		Event.source_entity_id = EntityId{100};
		Event.source_entity_kind = EntityKind::Player;
		Event.target_entity_id = EntityId{100};
		Event.target_entity_kind = EntityKind::Player;
		Event.cast_id = CastId{500};
		Event.skill_id = SkillId{11001};
		Event.skill_level = 2;
		Event.effective_amount = -15.0;
		Event.value_after = 75.0;
		return Event;
	}

	RuntimeEvent MakeStatusAppliedEvent(const std::uint64_t Sequence)
	{
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::StatusApplied;
		Event.occurred_at_ms = 1'400;
		Event.source_entity_id = EntityId{100};
		Event.source_entity_kind = EntityKind::Player;
		Event.target_entity_id = EntityId{200};
		Event.target_entity_kind = EntityKind::Monster;
		Event.cast_id = CastId{502};
		Event.skill_id = SkillId{11004};
		Event.skill_level = 4;
		Event.status_instance_id = EffectInstanceId{9'001};
		Event.status_effect_id = StatusEffectId{21'001};
		Event.status_stack_count = 2;
		Event.status_level = 4;
		Event.status_expires_at_ms = 6'400;
		Event.status_next_tick_at_ms = 2'400;
		return Event;
	}

	RuntimeEvent MakeStatusRemovedEvent(const std::uint64_t Sequence)
	{
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::StatusRemoved;
		Event.status_removal_reason = StatusRemovalReason::Dispelled;
		Event.occurred_at_ms = 1'500;
		Event.target_entity_id = EntityId{200};
		Event.target_entity_kind = EntityKind::Monster;
		Event.status_instance_id = EffectInstanceId{9'001};
		Event.status_effect_id = StatusEffectId{21'001};
		return Event;
	}

	RuntimeEvent MakeTeleportEvent(const std::uint64_t Sequence)
	{
		RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = RuntimeEventType::Teleport;
		Event.occurred_at_ms = 1'600;
		Event.source_entity_id = EntityId{100};
		Event.source_entity_kind = EntityKind::Player;
		Event.cast_id = CastId{503};
		Event.skill_id = SkillId{11205};
		Event.skill_level = 1;
		Event.target.kind = TargetKind::GroundPoint;
		Event.target.position_centimeters = {123.0, -456.0, 78.0};
		return Event;
	}

	RuntimeEventBatch MakeAllEventsBatch()
	{
		RuntimeEventBatch Batch;
		Batch.first_sequence = 10;
		Batch.latest_sequence = 16;
		Batch.server_timestamp_ms = 2'000;
		Batch.events = {
			MakeCastEvent(10),
			MakeDamageEvent(11),
			MakeHealingEvent(12),
			MakeResourceEvent(13),
			MakeStatusAppliedEvent(14),
			MakeStatusRemovedEvent(15),
			MakeTeleportEvent(16)};
		return Batch;
	}

	StatusSnapshotEntry MakeStatusEntry(const std::uint64_t InstanceId)
	{
		StatusSnapshotEntry Status;
		Status.status_instance_id = EffectInstanceId{InstanceId};
		Status.status_effect_id = StatusEffectId{
			static_cast<std::uint32_t>(20'000 + InstanceId)};
		Status.source_entity_id = EntityId{100};
		Status.source_entity_kind = EntityKind::Player;
		Status.target_entity_id = EntityId{200};
		Status.target_entity_kind = EntityKind::Monster;
		Status.status_level = 2;
		Status.stack_count = 3;
		Status.applied_at_ms = 1'000;
		Status.expires_at_ms = 5'000;
		Status.next_tick_at_ms = 2'000;
		return Status;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillEventWireRoundTripTest,
	"GameProtocol.Skill.EventWire.RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillEventWireRoundTripTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo::skill_event_wire;
	TestEqual(TEXT("Runtime event command"), CommandRuntimeEvents,
		static_cast<std::uint16_t>(3020));
	TestEqual(TEXT("Runtime recovery command"), CommandRuntimeRecovery,
		static_cast<std::uint16_t>(3021));
	TestEqual(TEXT("Schema version"), SchemaVersion, static_cast<std::uint16_t>(1));
	TestEqual(TEXT("Maximum event payload"), MaximumEventBatchPayloadBytes,
		static_cast<std::size_t>(6'176));
	TestTrue(TEXT("Maximum payload fits u16"),
		MaximumPayloadBytes <= std::numeric_limits<std::uint16_t>::max());

	const RuntimeEventBatch Batch = MakeAllEventsBatch();
	std::vector<std::uint8_t> Encoded;
	TestTrue(TEXT("All runtime event variants encode"),
		EncodeRuntimeEventBatch(Batch, Encoded));
	TestEqual(TEXT("Fixed event entry size"), Encoded.size(),
		RuntimeEventBatchHeaderBytes + 7 * RuntimeEventEntryBytes);
	TestEqual(TEXT("Little-endian schema byte"), Encoded[0], static_cast<std::uint8_t>(1));
	TestEqual(TEXT("Little-endian sequence byte"), Encoded[8], static_cast<std::uint8_t>(10));

	RuntimeEventBatch Decoded;
	TestTrue(TEXT("All runtime event variants decode"),
		DecodeRuntimeEventBatch(Encoded, Decoded));
	TestEqual(TEXT("Event count"), Decoded.events.size(), static_cast<std::size_t>(7));
	TestTrue(TEXT("Cast TargetSpec round trips"),
		Decoded.events[0].type == RuntimeEventType::Cast
		&& Decoded.events[0].target.entity.id.value == 200);
	TestTrue(TEXT("Damage quantities round trip"),
		Decoded.events[1].type == RuntimeEventType::Damage
		&& Decoded.events[1].effective_amount == 100.5);
	TestTrue(TEXT("Healing quantities round trip"),
		Decoded.events[2].type == RuntimeEventType::Healing
		&& Decoded.events[2].flag && Decoded.events[2].overheal_amount == 15.0);
	TestTrue(TEXT("Resource change round trips"),
		Decoded.events[3].type == RuntimeEventType::ResourceChanged
		&& Decoded.events[3].effective_amount == -15.0);
	TestTrue(TEXT("Status applied round trips"),
		Decoded.events[4].type == RuntimeEventType::StatusApplied
		&& Decoded.events[4].status_next_tick_at_ms == 2'400);
	TestTrue(TEXT("Status removed round trips"),
		Decoded.events[5].type == RuntimeEventType::StatusRemoved
		&& Decoded.events[5].status_removal_reason == StatusRemovalReason::Dispelled);
	TestTrue(TEXT("Teleport round trips"),
		Decoded.events[6].type == RuntimeEventType::Teleport
		&& Decoded.events[6].target.position_centimeters.y == -456.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillEventWireValidationTest,
	"GameProtocol.Skill.EventWire.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillEventWireValidationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo;
	using namespace mmo::skill_event_wire;
	std::vector<std::uint8_t> Encoded;

	RuntimeEventBatch Maximum;
	Maximum.first_sequence = 100;
	Maximum.latest_sequence = 131;
	Maximum.server_timestamp_ms = 2'000;
	for (std::uint64_t Sequence = 100; Sequence <= 131; ++Sequence)
		Maximum.events.push_back(MakeDamageEvent(Sequence));
	TestTrue(TEXT("32 event boundary encodes"),
		EncodeRuntimeEventBatch(Maximum, Encoded));
	TestEqual(TEXT("32 event boundary byte size"), Encoded.size(),
		MaximumEventBatchPayloadBytes);
	Maximum.events.push_back(MakeDamageEvent(132));
	Maximum.latest_sequence = 132;
	TestFalse(TEXT("33 events are rejected"), EncodeRuntimeEventBatch(Maximum, Encoded));

	RuntimeEventBatch InvalidBatch = MakeAllEventsBatch();
	InvalidBatch.events[2].sequence = InvalidBatch.events[1].sequence;
	TestFalse(TEXT("Non-increasing sequence is rejected"),
		EncodeRuntimeEventBatch(InvalidBatch, Encoded));
	InvalidBatch = MakeAllEventsBatch();
	InvalidBatch.events[2].sequence += 1;
	TestFalse(TEXT("Sequence gap is rejected"), EncodeRuntimeEventBatch(InvalidBatch, Encoded));

	RuntimeEvent InvalidEvent = MakeDamageEvent(1);
	InvalidEvent.source_entity_id = {};
	TestFalse(TEXT("Required zero id is rejected"), IsValidRuntimeEvent(InvalidEvent));
	InvalidEvent = MakeDamageEvent(1);
	InvalidEvent.attempted_amount = std::numeric_limits<double>::quiet_NaN();
	TestFalse(TEXT("NaN is rejected"), IsValidRuntimeEvent(InvalidEvent));
	InvalidEvent.attempted_amount = std::numeric_limits<double>::infinity();
	TestFalse(TEXT("Infinity is rejected"), IsValidRuntimeEvent(InvalidEvent));
	InvalidEvent = MakeCastEvent(1);
	InvalidEvent.damage_type = DamageType::Fire;
	TestFalse(TEXT("Noncanonical unused enum is rejected"), IsValidRuntimeEvent(InvalidEvent));
	InvalidEvent = MakeCastEvent(1);
	InvalidEvent.attempted_amount = -0.0;
	TestFalse(TEXT("Noncanonical negative zero is rejected"), IsValidRuntimeEvent(InvalidEvent));

	const RuntimeEventBatch ValidBatch = MakeAllEventsBatch();
	TestTrue(TEXT("Valid batch bytes prepared"), EncodeRuntimeEventBatch(ValidBatch, Encoded));
	RuntimeEventBatch DecodedBatch;
	std::vector<std::uint8_t> Damaged = Encoded;
	Damaged.pop_back();
	TestFalse(TEXT("Truncated batch is rejected"),
		DecodeRuntimeEventBatch(Damaged, DecodedBatch));
	Damaged = Encoded;
	Damaged.push_back(0);
	TestFalse(TEXT("Trailing batch byte is rejected"),
		DecodeRuntimeEventBatch(Damaged, DecodedBatch));
	Damaged = Encoded;
	Damaged[RuntimeEventBatchHeaderBytes + 8] = 99;
	TestFalse(TEXT("Invalid event enum is rejected"),
		DecodeRuntimeEventBatch(Damaged, DecodedBatch));
	Damaged = Encoded;
	Damaged[RuntimeEventBatchHeaderBytes + 11] =
		static_cast<std::uint8_t>(DamageType::Fire);
	TestFalse(TEXT("Wire noncanonical unused field is rejected"),
		DecodeRuntimeEventBatch(Damaged, DecodedBatch));

	RecoveryRequest Request{RequestId{55}, std::numeric_limits<std::uint64_t>::max()};
	TestTrue(TEXT("Maximum recovery cursor encodes"), EncodeRecoveryRequest(Request, Encoded));
	RecoveryRequest DecodedRequest;
	TestTrue(TEXT("Maximum recovery cursor decodes"),
		DecodeRecoveryRequest(Encoded, DecodedRequest));
	TestEqual(TEXT("Maximum recovery cursor round trips"),
		DecodedRequest.last_applied_sequence, std::numeric_limits<std::uint64_t>::max());
	Damaged = Encoded;
	Damaged[2] = 1;
	TestFalse(TEXT("Recovery reserved byte is rejected"),
		DecodeRecoveryRequest(Damaged, DecodedRequest));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillEventRecoverySnapshotTest,
	"GameProtocol.Skill.EventWire.RecoverySnapshot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillEventRecoverySnapshotTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo;
	using namespace mmo::skill_event_wire;
	RecoverySnapshot Snapshot;
	Snapshot.code = RecoveryResultCode::Success;
	Snapshot.request_id = RequestId{8'001};
	Snapshot.baseline_sequence = 90;
	Snapshot.latest_sequence = 100;
	Snapshot.server_timestamp_ms = 2'500;
	Snapshot.remaining_skill_energy = 73;
	Snapshot.statuses = {MakeStatusEntry(1), MakeStatusEntry(2)};

	std::vector<std::uint8_t> Encoded;
	TestTrue(TEXT("Recovery snapshot encodes"), EncodeRecoverySnapshot(Snapshot, Encoded));
	RecoverySnapshot Decoded;
	TestTrue(TEXT("Recovery snapshot decodes"), DecodeRecoverySnapshot(Encoded, Decoded));
	TestTrue(TEXT("Clear-replace recovery state round trips"),
		Decoded.succeeded() && Decoded.latest_sequence == 100
		&& Decoded.remaining_skill_energy == 73 && Decoded.statuses.size() == 2
		&& Decoded.statuses[1].status_instance_id.value == 2);

	Snapshot.statuses.clear();
	for (std::uint64_t Id = 1; Id <= MaximumSnapshotStatuses; ++Id)
		Snapshot.statuses.push_back(MakeStatusEntry(Id));
	TestTrue(TEXT("64 status boundary encodes"), EncodeRecoverySnapshot(Snapshot, Encoded));
	TestEqual(TEXT("64 status boundary byte size"), Encoded.size(),
		MaximumRecoverySnapshotPayloadBytes);
	Snapshot.statuses.push_back(MakeStatusEntry(65));
	TestFalse(TEXT("65 statuses are rejected"), EncodeRecoverySnapshot(Snapshot, Encoded));

	Snapshot.statuses = {MakeStatusEntry(1)};
	Snapshot.baseline_sequence = 0;
	TestFalse(TEXT("Missing retained baseline is rejected"),
		EncodeRecoverySnapshot(Snapshot, Encoded));
	Snapshot.baseline_sequence = 101;
	TestFalse(TEXT("Baseline after latest is rejected"),
		EncodeRecoverySnapshot(Snapshot, Encoded));
	Snapshot.baseline_sequence = 90;
	Snapshot.statuses[0].stack_count = 0;
	TestFalse(TEXT("Zero status stack is rejected"),
		EncodeRecoverySnapshot(Snapshot, Encoded));

	RecoverySnapshot Ahead;
	Ahead.code = RecoveryResultCode::SequenceAhead;
	Ahead.request_id = RequestId{9'001};
	TestTrue(TEXT("Sequence-ahead gap result encodes"),
		EncodeRecoverySnapshot(Ahead, Encoded));
	TestTrue(TEXT("Sequence-ahead gap result decodes"),
		DecodeRecoverySnapshot(Encoded, Decoded)
		&& Decoded.code == RecoveryResultCode::SequenceAhead
		&& Decoded.statuses.empty());
	Ahead.latest_sequence = 1;
	TestFalse(TEXT("Failure cannot carry partial snapshot state"),
		EncodeRecoverySnapshot(Ahead, Encoded));

	Snapshot = {};
	Snapshot.code = RecoveryResultCode::Success;
	Snapshot.request_id = RequestId{8'002};
	Snapshot.server_timestamp_ms = 2'500;
	Snapshot.remaining_skill_energy = 73;
	TestTrue(TEXT("Pre-event empty-sequence snapshot encodes"),
		EncodeRecoverySnapshot(Snapshot, Encoded));
	std::vector<std::uint8_t> Damaged = Encoded;
	Damaged.push_back(0);
	TestFalse(TEXT("Snapshot trailing byte is rejected"),
		DecodeRecoverySnapshot(Damaged, Decoded));
	Damaged = Encoded;
	Damaged[2] = 99;
	TestFalse(TEXT("Invalid recovery result enum is rejected"),
		DecodeRecoverySnapshot(Damaged, Decoded));
	return true;
}

#endif
