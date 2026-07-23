#include "MMO/Domain/SkillEventWireProtocolV2.h"

#include "Misc/AutomationTest.h"

#include <array>
#include <limits>
#include <vector>

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	using namespace mmo;
	namespace wire_v1 = mmo::skill_event_wire;
	namespace wire_v2 = mmo::skill_event_wire::v2;

	wire_v1::RuntimeEvent MakeV2DamageBase(const std::uint64_t Sequence)
	{
		wire_v1::RuntimeEvent Event;
		Event.sequence = Sequence;
		Event.type = wire_v1::RuntimeEventType::Damage;
		Event.damage_type = DamageType::Physical;
		Event.hit_outcome = wire_v1::HitOutcome::Hit;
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

	wire_v2::RuntimeEvent MakeV2DamageEvent(const std::uint64_t Sequence)
	{
		wire_v2::RuntimeEvent Event;
		Event.base = MakeV2DamageBase(Sequence);
		return Event;
	}

	wire_v2::RuntimeEvent MakeCooldownEvent(const std::uint64_t Sequence)
	{
		wire_v2::RuntimeEvent Event;
		Event.base.sequence = Sequence;
		Event.base.type = wire_v1::RuntimeEventType::CooldownChanged;
		Event.base.occurred_at_ms = 1'200;
		Event.base.source_entity_id = EntityId{100};
		Event.base.source_entity_kind = EntityKind::Player;
		Event.base.cast_id = CastId{501};
		Event.base.skill_id = SkillId{11002};
		Event.base.skill_level = 3;
		Event.cooldown_group_id = CooldownGroupId{44};
		Event.available_charges = 0;
		Event.maximum_charges = 1;
		Event.skill_ready_at_ms = 4'000;
		Event.next_charge_at_ms = 4'000;
		Event.global_ready_at_ms = 2'500;
		return Event;
	}

	wire_v2::RuntimeEventBatch MakeV2Batch()
	{
		wire_v2::RuntimeEventBatch Batch;
		Batch.identity = {901, CharacterId{902}, WorldInstanceId{903}};
		Batch.base_runtime_revision = 5;
		Batch.runtime_revision = 6;
		Batch.first_sequence = 10;
		Batch.latest_sequence = 11;
		Batch.server_timestamp_ms = 2'000;
		Batch.fragment_index = 0;
		Batch.fragment_count = 1;
		Batch.total_event_count = 2;
		Batch.events = {MakeV2DamageEvent(10), MakeCooldownEvent(11)};
		return Batch;
	}

	std::vector<wire_v2::RuntimeEventBatch> MakeTransactionFragments(
		const std::uint16_t EventCount)
	{
		std::vector<wire_v2::RuntimeEventBatch> Fragments;
		if (EventCount == 0 || EventCount > wire_v2::MaximumTransactionEvents)
		{
			return Fragments;
		}
		const std::uint16_t FragmentCount = static_cast<std::uint16_t>(
			(EventCount + wire_v2::MaximumFragmentEvents - 1)
			/ wire_v2::MaximumFragmentEvents);
		Fragments.reserve(FragmentCount);
		for (std::uint16_t FragmentIndex = 0;
			FragmentIndex < FragmentCount; ++FragmentIndex)
		{
			wire_v2::RuntimeEventBatch Batch;
			Batch.identity = {901, CharacterId{902}, WorldInstanceId{903}};
			Batch.base_runtime_revision = 1;
			Batch.runtime_revision = 2;
			Batch.first_sequence = 1;
			Batch.latest_sequence = EventCount;
			Batch.server_timestamp_ms = 2'000;
			Batch.fragment_index = FragmentIndex;
			Batch.fragment_count = FragmentCount;
			Batch.total_event_count = EventCount;
			const std::uint16_t First = static_cast<std::uint16_t>(
				FragmentIndex * wire_v2::MaximumFragmentEvents + 1);
			const std::uint16_t Last = static_cast<std::uint16_t>(std::min<std::size_t>(
				EventCount, First + wire_v2::MaximumFragmentEvents - 1));
			for (std::uint16_t Sequence = First; Sequence <= Last; ++Sequence)
			{
				Batch.events.push_back(MakeV2DamageEvent(Sequence));
			}
			Fragments.push_back(std::move(Batch));
		}
		return Fragments;
	}

	void OverwriteU64(std::vector<std::uint8_t>& Bytes,
		const std::size_t Offset, const std::uint64_t Value)
	{
		for (std::uint32_t Shift = 0; Shift < 64; Shift += 8)
			Bytes[Offset + Shift / 8] =
				static_cast<std::uint8_t>(Value >> Shift);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillEventWireV2RoundTripTest,
	"GameProtocol.Skill.EventWireV2.RoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillEventWireV2RoundTripTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo::skill_event_wire::v2;
	TestEqual(TEXT("Schema version"), SchemaVersion,
		static_cast<std::uint16_t>(2));
	TestEqual(TEXT("Event header bytes"), RuntimeEventBatchHeaderBytes,
		static_cast<std::size_t>(80));
	TestEqual(TEXT("Event entry bytes"), RuntimeEventEntryBytes,
		static_cast<std::size_t>(224));
	TestEqual(TEXT("Recovery request bytes"), RecoveryRequestBytes,
		static_cast<std::size_t>(64));
	TestEqual(TEXT("Recovery response bytes"), RecoveryResponseBytes,
		static_cast<std::size_t>(72));
	TestEqual(TEXT("Maximum fragment payload"), MaximumPayloadBytes,
		static_cast<std::size_t>(7'248));
	TestTrue(TEXT("Maximum payload fits u16"),
		MaximumPayloadBytes <= std::numeric_limits<std::uint16_t>::max());

	const RuntimeEventBatch Batch = MakeV2Batch();
	std::vector<std::uint8_t> Encoded;
	TestTrue(TEXT("Damage and cooldown batch encodes"),
		EncodeRuntimeEventBatch(Batch, Encoded));
	TestEqual(TEXT("Exact batch byte size"), Encoded.size(),
		RuntimeEventBatchHeaderBytes + 2 * RuntimeEventEntryBytes);
	TestEqual(TEXT("Little-endian schema byte"), Encoded[0],
		static_cast<std::uint8_t>(2));
	TestEqual(TEXT("Event count offset"), Encoded[4],
		static_cast<std::uint8_t>(2));
	TestEqual(TEXT("Session id offset"), Encoded[16],
		static_cast<std::uint8_t>(901 & 0xff));
	TestEqual(TEXT("Character id offset"), Encoded[24],
		static_cast<std::uint8_t>(902 & 0xff));
	TestEqual(TEXT("World id offset"), Encoded[32],
		static_cast<std::uint8_t>(903 & 0xff));
	TestEqual(TEXT("First sequence offset"), Encoded[56],
		static_cast<std::uint8_t>(10));

	RuntimeEventBatch Decoded;
	TestTrue(TEXT("Damage and cooldown batch decodes"),
		DecodeRuntimeEventBatch(Encoded, Decoded));
	TestTrue(TEXT("Runtime identity and revisions round trip"),
		Decoded.identity.session_id == 901
		&& Decoded.identity.character_id.value == 902
		&& Decoded.identity.world_instance_id.value == 903
		&& Decoded.base_runtime_revision == 5
		&& Decoded.runtime_revision == 6);
	TestTrue(TEXT("Cooldown tail round trips"),
		Decoded.events.size() == 2
		&& Decoded.events[1].base.type
			== wire_v1::RuntimeEventType::CooldownChanged
		&& Decoded.events[1].cooldown_group_id.value == 44
		&& Decoded.events[1].maximum_charges == 1
		&& Decoded.events[1].skill_ready_at_ms == 4'000
		&& Decoded.events[1].global_ready_at_ms == 2'500);

	wire_v1::RuntimeEventBatch V1Batch;
	V1Batch.first_sequence = 11;
	V1Batch.latest_sequence = 11;
	V1Batch.server_timestamp_ms = 2'000;
	V1Batch.events = {MakeCooldownEvent(11).base};
	TestFalse(TEXT("Schema v1 still rejects schema-v2 cooldown events"),
		wire_v1::EncodeRuntimeEventBatch(V1Batch, Encoded));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillEventWireV2ValidationTest,
	"GameProtocol.Skill.EventWireV2.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillEventWireV2ValidationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo::skill_event_wire::v2;
	std::vector<std::uint8_t> Encoded;
	for (const std::uint16_t EventCount : {1, 32, 33, 256})
	{
		std::vector<RuntimeEventBatch> BoundaryFragments =
			MakeTransactionFragments(EventCount);
		TestEqual(FString::Printf(TEXT("%u events use the canonical fragment count"),
			EventCount), static_cast<int32>(BoundaryFragments.size()),
			static_cast<int32>((EventCount + MaximumFragmentEvents - 1)
				/ MaximumFragmentEvents));
		bool bAllFragmentsEncoded = true;
		for (const RuntimeEventBatch& BoundaryFragment : BoundaryFragments)
		{
			bAllFragmentsEncoded = bAllFragmentsEncoded
				&& EncodeRuntimeEventBatch(BoundaryFragment, Encoded);
		}
		TestTrue(FString::Printf(TEXT("%u-event transaction fragments encode"),
			EventCount), bAllFragmentsEncoded);
		RuntimeEventTransaction BoundaryTransaction;
		TestTrue(FString::Printf(TEXT("%u-event transaction assembles"),
			EventCount), AssembleRuntimeEventTransaction(
				BoundaryFragments, BoundaryTransaction));
		TestEqual(FString::Printf(TEXT("%u-event transaction is complete"),
			EventCount), static_cast<int32>(BoundaryTransaction.events.size()),
			static_cast<int32>(EventCount));
	}

	std::vector<RuntimeEventBatch> MaximumSizedFragments =
		MakeTransactionFragments(256);
	std::vector<RuntimeEventBatch> IncompleteFragments = MaximumSizedFragments;
	IncompleteFragments.pop_back();
	RuntimeEventTransaction IncompleteTransaction;
	TestFalse(TEXT("An incomplete eight-fragment transaction is rejected"),
		AssembleRuntimeEventTransaction(IncompleteFragments,
			IncompleteTransaction));
	RuntimeEventBatch TooLarge = MaximumSizedFragments.front();
	TooLarge.total_event_count = 257;
	TooLarge.fragment_count = 9;
	TestFalse(TEXT("A 257-event transaction cannot be encoded"),
		EncodeRuntimeEventBatch(TooLarge, Encoded));

	RuntimeEventBatch Fragment0;
	Fragment0.identity = {901, CharacterId{902}, WorldInstanceId{903}};
	Fragment0.base_runtime_revision = 20;
	Fragment0.runtime_revision = 21;
	Fragment0.first_sequence = 100;
	Fragment0.latest_sequence = 132;
	Fragment0.server_timestamp_ms = 2'000;
	Fragment0.fragment_index = 0;
	Fragment0.fragment_count = 2;
	Fragment0.total_event_count = 33;
	for (std::uint64_t Sequence = 100; Sequence <= 131; ++Sequence)
		Fragment0.events.push_back(MakeV2DamageEvent(Sequence));
	TestTrue(TEXT("First canonical 32-event fragment encodes"),
		EncodeRuntimeEventBatch(Fragment0, Encoded));
	TestEqual(TEXT("32-event fragment reaches payload bound"), Encoded.size(),
		MaximumPayloadBytes);

	RuntimeEventBatch Fragment1 = Fragment0;
	Fragment1.fragment_index = 1;
	Fragment1.events = {MakeV2DamageEvent(132)};
	TestTrue(TEXT("Final one-event fragment encodes"),
		EncodeRuntimeEventBatch(Fragment1, Encoded));
	std::array<RuntimeEventBatch, 2> Fragments{Fragment0, Fragment1};
	RuntimeEventTransaction Transaction;
	TestTrue(TEXT("In-order fragments assemble atomically"),
		AssembleRuntimeEventTransaction(Fragments, Transaction));
	TestTrue(TEXT("Assembled transaction is globally ordered"),
		Transaction.events.size() == 33
		&& Transaction.events.front().base.sequence == 100
		&& Transaction.events.back().base.sequence == 132
		&& Transaction.base_runtime_revision == 20
		&& Transaction.runtime_revision == 21);
	Fragments = {Fragment1, Fragment0};
	TestFalse(TEXT("Out-of-order fragments are rejected in P0"),
		AssembleRuntimeEventTransaction(Fragments, Transaction));
	std::array<RuntimeEventBatch, 2> Duplicates{Fragment0, Fragment0};
	TestFalse(TEXT("Duplicate fragment index is rejected"),
		AssembleRuntimeEventTransaction(Duplicates, Transaction));
	Fragments = {Fragment0, Fragment1};
	Fragments[1].server_timestamp_ms += 1;
	TestFalse(TEXT("Fragment header mismatch is rejected"),
		AssembleRuntimeEventTransaction(Fragments, Transaction));
	const auto RejectMismatchedFragment = [this, &Fragment0, &Fragment1,
		&Transaction](const TCHAR* Label,
		const TFunctionRef<void(RuntimeEventBatch&)>& Mutate)
	{
		std::array<RuntimeEventBatch, 2> Candidate{Fragment0, Fragment1};
		Mutate(Candidate[1]);
		TestFalse(Label,
			wire_v2::AssembleRuntimeEventTransaction(Candidate, Transaction));
	};
	RejectMismatchedFragment(TEXT("Session mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.identity.session_id; });
	RejectMismatchedFragment(TEXT("Character mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.identity.character_id.value; });
	RejectMismatchedFragment(TEXT("World mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.identity.world_instance_id.value; });
	RejectMismatchedFragment(TEXT("Base revision mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.base_runtime_revision; });
	RejectMismatchedFragment(TEXT("Runtime revision mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.runtime_revision; });
	RejectMismatchedFragment(TEXT("First sequence mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.first_sequence; });
	RejectMismatchedFragment(TEXT("Latest sequence mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.latest_sequence; });
	RejectMismatchedFragment(TEXT("Transaction timestamp mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.server_timestamp_ms; });
	RejectMismatchedFragment(TEXT("Fragment count mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { ++Batch.fragment_count; });
	RejectMismatchedFragment(TEXT("Total event count mismatch is rejected"),
		[](RuntimeEventBatch& Batch) { --Batch.total_event_count; });
	Fragments = {Fragment0, Fragment1};
	Fragments[0].events.back().base.occurred_at_ms = 1'200;
	TestFalse(TEXT("Cross-fragment time regression is rejected"),
		AssembleRuntimeEventTransaction(Fragments, Transaction));

	RuntimeEventBatch Invalid = MakeV2Batch();
	Invalid.identity.session_id = 0;
	TestFalse(TEXT("Zero session identity is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.identity.world_instance_id = {};
	TestFalse(TEXT("Zero world identity is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.runtime_revision = Invalid.base_runtime_revision + 2;
	TestFalse(TEXT("Non-consecutive runtime revision is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.base_runtime_revision = 1;
	Invalid.runtime_revision = 2;
	TestFalse(TEXT("Unreachable baseline position is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.server_timestamp_ms = 0;
	TestFalse(TEXT("Unset batch timestamp is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.events[0].base.occurred_at_ms = 0;
	TestFalse(TEXT("Unset event timestamp is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.events[0].base.occurred_at_ms = 1'300;
	TestFalse(TEXT("Regressing event timestamps are rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.events[1].base.sequence += 1;
	TestFalse(TEXT("Sequence gap is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.events[0].global_ready_at_ms = 2'500;
	TestFalse(TEXT("Non-cooldown event cannot carry cooldown tail"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.events[1].available_charges = 2;
	TestFalse(TEXT("Available charges cannot exceed maximum"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = MakeV2Batch();
	Invalid.events[1].available_charges = 0;
	Invalid.events[1].maximum_charges = 0;
	Invalid.events[1].next_charge_at_ms = 0;
	TestFalse(TEXT("Zero maximum charges are rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = Fragment0;
	Invalid.events.pop_back();
	TestFalse(TEXT("Noncanonical fragment event count is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));
	Invalid = Fragment0;
	Invalid.fragment_count = 3;
	TestFalse(TEXT("Noncanonical fragment count is rejected"),
		EncodeRuntimeEventBatch(Invalid, Encoded));

	const RuntimeEventBatch Valid = MakeV2Batch();
	TestTrue(TEXT("Valid v2 bytes prepared"),
		EncodeRuntimeEventBatch(Valid, Encoded));
	RuntimeEventBatch Decoded;
	std::vector<std::uint8_t> Damaged = Encoded;
	Damaged.pop_back();
	TestFalse(TEXT("Truncated batch is rejected"),
		DecodeRuntimeEventBatch(Damaged, Decoded));
	Damaged = Encoded;
	Damaged.push_back(0);
	TestFalse(TEXT("Trailing batch byte is rejected"),
		DecodeRuntimeEventBatch(Damaged, Decoded));
	Damaged = Encoded;
	Damaged[12] = 1;
	TestFalse(TEXT("Header reserved field is rejected"),
		DecodeRuntimeEventBatch(Damaged, Decoded));
	Damaged = Encoded;
	OverwriteU64(Damaged, 32, 0);
	TestFalse(TEXT("Wire zero world identity is rejected"),
		DecodeRuntimeEventBatch(Damaged, Decoded));
	Damaged = Encoded;
	Damaged[RuntimeEventBatchHeaderBytes + RuntimeEventEntryBytes + 196] = 2;
	TestFalse(TEXT("Wire available charges above maximum are rejected"),
		DecodeRuntimeEventBatch(Damaged, Decoded));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillEventWireV2RecoveryTest,
	"GameProtocol.Skill.EventWireV2.Recovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillEventWireV2RecoveryTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo::skill_event_wire::v2;
	std::vector<std::uint8_t> Encoded;
	TestEqual(TEXT("P0 full-resync disposition value"),
		static_cast<std::uint8_t>(RecoveryDisposition::FullResyncBarrier),
		static_cast<std::uint8_t>(3));

	RecoveryRequest Bind;
	Bind.operation = RecoveryOperation::BindBaseline;
	Bind.request_id = RequestId{55};
	Bind.identity.character_id = CharacterId{902};
	Bind.identity.world_instance_id = WorldInstanceId{903};
	TestTrue(TEXT("Initial baseline request encodes"),
		EncodeRecoveryRequest(Bind, Encoded));
	TestEqual(TEXT("Initial baseline request has fixed size"), Encoded.size(),
		RecoveryRequestBytes);
	RecoveryRequest DecodedRequest;
	TestTrue(TEXT("Initial baseline request round trips"),
		DecodeRecoveryRequest(Encoded, DecodedRequest)
		&& DecodedRequest.operation == RecoveryOperation::BindBaseline
		&& DecodedRequest.identity.session_id == 0
		&& DecodedRequest.identity.world_instance_id.value == 903);
	Bind.barrier_id = 99;
	TestFalse(TEXT("World barrier cannot be consumed by a skill baseline"),
		EncodeRecoveryRequest(Bind, Encoded));
	Bind.barrier_id = 0;

	RecoveryRequest Recover;
	Recover.operation = RecoveryOperation::RecoverGap;
	Recover.request_id = RequestId{56};
	Recover.identity = {901, CharacterId{902}, WorldInstanceId{903}};
	Recover.last_applied_sequence = 10;
	Recover.known_runtime_revision = 6;
	TestTrue(TEXT("Gap recovery request round trips"),
		EncodeRecoveryRequest(Recover, Encoded)
		&& DecodeRecoveryRequest(Encoded, DecodedRequest)
		&& DecodedRequest.last_applied_sequence == 10
		&& DecodedRequest.known_runtime_revision == 6);
	Recover.barrier_id = 1;
	TestFalse(TEXT("Gap recovery cannot reuse a resync barrier"),
		EncodeRecoveryRequest(Recover, Encoded));
	Recover.barrier_id = 0;
	Recover.last_applied_sequence = 0;
	Recover.known_runtime_revision = 6;
	TestFalse(TEXT("Unreachable recovery cursor is rejected"),
		EncodeRecoveryRequest(Recover, Encoded));
	Recover.last_applied_sequence = 10;
	Recover.known_runtime_revision = 6;

	RecoveryResponse Response;
	Response.code = RecoveryResultCode::Success;
	Response.disposition = RecoveryDisposition::BaselineEstablished;
	Response.request_id = RequestId{55};
	Response.identity = {901, CharacterId{902}, WorldInstanceId{903}};
	Response.server_runtime_revision = 1;
	Response.server_timestamp_ms = 2'000;
	TestTrue(TEXT("Baseline response encodes"),
		EncodeRecoveryResponse(Response, Encoded));
	TestEqual(TEXT("Baseline response has fixed size"), Encoded.size(),
		RecoveryResponseBytes);
	RecoveryResponse DecodedResponse;
	TestTrue(TEXT("Baseline response round trips"),
		DecodeRecoveryResponse(Encoded, DecodedResponse)
		&& DecodedResponse.disposition
			== RecoveryDisposition::BaselineEstablished
		&& DecodedResponse.identity.session_id == 901);
	TestTrue(TEXT("Baseline response matches bind request"),
		IsValidRecoveryResponseForRequest(Bind, Response));
	RecoveryResponse Mismatched = Response;
	Mismatched.identity.character_id = CharacterId{999};
	TestFalse(TEXT("Baseline response cannot change character"),
		IsValidRecoveryResponseForRequest(Bind, Mismatched));

	Response.disposition = RecoveryDisposition::NoChange;
	Response.server_sequence = 10;
	Response.server_runtime_revision = 6;
	Response.request_id = RequestId{56};
	TestTrue(TEXT("No-change response round trips"),
		EncodeRecoveryResponse(Response, Encoded)
		&& DecodeRecoveryResponse(Encoded, DecodedResponse)
		&& DecodedResponse.server_sequence == 10);
	TestTrue(TEXT("No-change response matches exact recovery cursor"),
		IsValidRecoveryResponseForRequest(Recover, Response));
	Mismatched = Response;
	Mismatched.server_sequence = 11;
	TestFalse(TEXT("No-change response cannot advance the cursor"),
		IsValidRecoveryResponseForRequest(Recover, Mismatched));

	Response.code = RecoveryResultCode::FullResyncRequired;
	Response.disposition = RecoveryDisposition::FullResyncBarrier;
	Response.resync_scope = wire_v2::RecoveryResyncScope::WorldSession;
	Response.server_sequence = 0;
	Response.server_runtime_revision = 0;
	Response.barrier_id = 99;
	TestTrue(TEXT("Full world-session resync barrier round trips"),
		EncodeRecoveryResponse(Response, Encoded)
		&& DecodeRecoveryResponse(Encoded, DecodedResponse)
		&& DecodedResponse.barrier_id == 99
		&& DecodedResponse.resync_scope
			== wire_v2::RecoveryResyncScope::WorldSession);
	TestTrue(TEXT("Full resync barrier matches gap request"),
		IsValidRecoveryResponseForRequest(Recover, Response));
	Response.request_id = RequestId{55};
	TestTrue(TEXT("Post-event bind retry may fail closed behind a world barrier"),
		IsValidRecoveryResponseForRequest(Bind, Response));
	Response.identity.character_id = CharacterId{999};
	TestFalse(TEXT("Bind barrier cannot change character identity"),
		IsValidRecoveryResponseForRequest(Bind, Response));
	Response.identity.character_id = CharacterId{902};

	RecoveryResponse Failure;
	Failure.code = RecoveryResultCode::InvalidRequest;
	Failure.request_id = RequestId{57};
	TestTrue(TEXT("Canonical plain failure round trips"),
		EncodeRecoveryResponse(Failure, Encoded)
		&& DecodeRecoveryResponse(Encoded, DecodedResponse));
	Failure.identity = {901, CharacterId{902}, WorldInstanceId{903}};
	TestFalse(TEXT("Plain failure cannot carry partial identity"),
		EncodeRecoveryResponse(Failure, Encoded));

	Response = {};
	Response.code = RecoveryResultCode::Success;
	Response.request_id = RequestId{58};
	TestFalse(TEXT("Success requires an explicit disposition"),
		EncodeRecoveryResponse(Response, Encoded));
	Response = {};
	Response.code = RecoveryResultCode::Success;
	Response.disposition = RecoveryDisposition::BaselineEstablished;
	Response.request_id = RequestId{59};
	Response.identity = {901, CharacterId{902}, WorldInstanceId{903}};
	Response.server_runtime_revision = 1;
	Response.server_timestamp_ms = 0;
	TestFalse(TEXT("Successful recovery requires a set server timestamp"),
		EncodeRecoveryResponse(Response, Encoded));
	return true;
}

#endif
