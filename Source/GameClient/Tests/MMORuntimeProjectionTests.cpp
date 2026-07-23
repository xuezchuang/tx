#include "Character/PlayerCharacter.h"

#include "Attributes/AttributeComponent.h"
#include "Config/ConfigManager.h"
#include "MMO/MMOCharacterGameplayStateSubsystem.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/Domain/SkillEventWireProtocolV2.h"
#include "Network/MMONetworkSubsystem.h"
#include "Skill/SkillComponent.h"

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

#include <vector>

#if WITH_DEV_AUTOMATION_TESTS

namespace MMORuntimeProjectionTests
{
	struct FGameInstanceContext
	{
		UGameInstance* GameInstance = nullptr;

		FGameInstanceContext()
		{
			GameInstance = NewObject<UGameInstance>();
			GameInstance->AddToRoot();
			GameInstance->Init();
		}

		~FGameInstanceContext()
		{
			if (!GameInstance) return;
			GameInstance->Shutdown();
			GameInstance->RemoveFromRoot();
		}
	};

	mmo::skill_event_wire::v2::RuntimeEvent MakeCooldownEvent(
		const uint64 Sequence, const int64 OccurredAtMs)
	{
		mmo::skill_event_wire::v2::RuntimeEvent Event;
		Event.base.sequence = Sequence;
		Event.base.type =
			mmo::skill_event_wire::RuntimeEventType::CooldownChanged;
		Event.base.occurred_at_ms = OccurredAtMs;
		Event.base.source_entity_id = mmo::EntityId{202};
		Event.base.source_entity_kind = mmo::EntityKind::Player;
		Event.base.cast_id = mmo::CastId{700 + Sequence};
		Event.base.skill_id = mmo::SkillId{11'001};
		Event.base.skill_level = 2;
		Event.cooldown_group_id = mmo::CooldownGroupId{901};
		Event.available_charges = 0;
		Event.maximum_charges = 2;
		Event.skill_ready_at_ms = 20'000;
		Event.next_charge_at_ms = 20'000;
		Event.global_ready_at_ms = 20'000;
		return Event;
	}

	TArray<uint8> EncodeEventBatch(
		const mmo::skill_event_wire::v2::RuntimeEventBatch& Batch)
	{
		std::vector<std::uint8_t> Encoded;
		mmo::skill_event_wire::v2::EncodeRuntimeEventBatch(Batch, Encoded);
		TArray<uint8> Payload;
		Payload.Append(reinterpret_cast<const uint8*>(Encoded.data()),
			static_cast<int32>(Encoded.size()));
		return Payload;
	}

	TArray<uint8> EncodeRecoveryResponse(
		const mmo::skill_event_wire::v2::RecoveryResponse& Response)
	{
		std::vector<std::uint8_t> Encoded;
		mmo::skill_event_wire::v2::EncodeRecoveryResponse(Response, Encoded);
		TArray<uint8> Payload;
		Payload.Append(reinterpret_cast<const uint8*>(Encoded.data()),
			static_cast<int32>(Encoded.size()));
		return Payload;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOPlayerRuntimeResourceProjectionTest,
	"GameClient.MMO.Runtime.LocalResourceProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOPlayerRuntimeResourceProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UAttributeComponent* Attributes = NewObject<UAttributeComponent>();
	USkillComponent* Skills = NewObject<USkillComponent>();

	FMMOClientRuntimeResourceState Health;
	Health.EventSequence = 1;
	Health.Target.EntityId = 100;
	Health.Target.Kind = EMMOClientEntityKind::Player;
	Health.ResourceType = EMMOClientResourceType::Health;
	Health.ValueAfter = 35.0;
	Health.OccurredAtMs = 1'000;
	TestFalse(TEXT("Another entity cannot mutate local resources"),
		APlayerCharacter::ApplyMMORuntimeResourceProjection(
			200, Health, Attributes, Skills));
	TestEqual(TEXT("Filtered health remains unchanged"),
		Attributes->GetCurrentHealth(), 100.0f);

	TestTrue(TEXT("The local entity health projection applies"),
		APlayerCharacter::ApplyMMORuntimeResourceProjection(
			100, Health, Attributes, Skills));
	TestEqual(TEXT("Local health uses the absolute server value"),
		Attributes->GetCurrentHealth(), 35.0f);
	TestTrue(TEXT("A runtime resource activates authoritative combat state"),
		Attributes->IsAuthoritativeCombatStateActive());

	FMMOClientRuntimeResourceState Energy = Health;
	Energy.EventSequence = 2;
	Energy.ResourceType = EMMOClientResourceType::Energy;
	Energy.ValueAfter = 18.0;
	Energy.OccurredAtMs = 2'000;
	TestTrue(TEXT("The local entity skill-energy projection applies"),
		APlayerCharacter::ApplyMMORuntimeResourceProjection(
			100, Energy, Attributes, Skills));
	TestEqual(TEXT("Skill component receives exact runtime energy"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 18);
	TestEqual(TEXT("HUD mana bridge receives the same exact energy"),
		Attributes->GetCurrentMana(), 18.0f);

	Energy.Target.EntityId = 101;
	Energy.EventSequence = 3;
	Energy.ValueAfter = 99.0;
	TestFalse(TEXT("Unrelated later energy remains filtered"),
		APlayerCharacter::ApplyMMORuntimeResourceProjection(
			100, Energy, Attributes, Skills));
	TestEqual(TEXT("Filtered energy cannot overwrite local state"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 18);

	APlayerCharacter::ClearMMORuntimeProjectionState(Attributes, Skills);
	TestFalse(TEXT("A world-session reset clears the authoritative combat flag"),
		Attributes->IsAuthoritativeCombatStateActive());
	TestFalse(TEXT("A world-session reset clears runtime skill energy"),
		Skills->HasAuthoritativeSkillEnergy());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMONetworkRuntimeRecoveryPolicyTest,
	"GameClient.MMO.Runtime.RecoveryRetryPolicy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMONetworkRuntimeRecoveryPolicyTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UMMONetworkSubsystem* Network =
		NewObject<UMMONetworkSubsystem>(GameInstance);
	UMMOCombatStateSubsystem* CombatState =
		NewObject<UMMOCombatStateSubsystem>(GameInstance);
	Network->ConnectionState = EMMONetworkState::Connected;
	Network->DesiredRole = UMMONetworkSubsystem::EEndpointRole::Gate;
	Network->bWorldSessionReady = true;
	TestTrue(TEXT("A malformed/gapped stream can queue recovery"),
		Network->RequestRuntimeEventRecovery(1.0, CombatState));
	TestEqual(TEXT("The first trigger queues exactly one recovery frame"),
		Network->SendQueue.Num(), 1);
	TestTrue(TEXT("Repeated triggers share the pending recovery"),
		Network->RequestRuntimeEventRecovery(1.1, CombatState));
	TestEqual(TEXT("Repeated triggers cannot create a request storm"),
		Network->SendQueue.Num(), 1);
	CombatState->CancelRuntimeRecovery();
	Network->ResetRuntimeEventRecovery();
	Network->SendQueue.Reset();

	Network->bRuntimeEventRecoveryRequired = true;
	Network->RuntimeEventRecoveryAttemptCount = 1;
	TestTrue(TEXT("First timeout schedules one bounded retry"),
		Network->ScheduleRuntimeEventRecoveryRetry(10.0));
	TestTrue(TEXT("The first retry is delayed"),
		FMath::IsNearlyEqual(Network->RuntimeEventRecoveryRetryAtSeconds, 10.5));

	Network->bRuntimeEventRecoveryRetryScheduled = false;
	Network->RuntimeEventRecoveryAttemptCount = 2;
	TestTrue(TEXT("Second timeout schedules the final retry"),
		Network->ScheduleRuntimeEventRecoveryRetry(20.0));
	TestTrue(TEXT("Retry backoff is bounded and increases"),
		FMath::IsNearlyEqual(Network->RuntimeEventRecoveryRetryAtSeconds, 21.0));

	Network->bRuntimeEventRecoveryRetryScheduled = false;
	Network->RuntimeEventRecoveryAttemptCount = 3;
	TestFalse(TEXT("The retry policy stops after three attempts"),
		Network->ScheduleRuntimeEventRecoveryRetry(30.0));
	TestTrue(TEXT("Exhaustion exposes an explicit degraded state"),
		Network->IsRuntimeEventRecoveryDegraded());
	TestFalse(TEXT("A degraded policy cannot schedule a request storm"),
		Network->ScheduleRuntimeEventRecoveryRetry(31.0));

	Network->ResetRuntimeEventRecovery();
	TestFalse(TEXT("A new world-session boundary clears degradation"),
		Network->IsRuntimeEventRecoveryDegraded());
	TestEqual(TEXT("A new recovery cycle starts with no attempts"),
		Network->RuntimeEventRecoveryAttemptCount, 0);

	Network->bSkillBookResyncRequired = true;
	Network->SkillBookResyncRequestIdFloor = 4'001;
	Network->RequiredSkillBookRevisionAfterMutation = 19;
	TestTrue(TEXT("Leaving the current world session succeeds"),
		Network->SetWorldSessionReady(false));
	TestFalse(TEXT("A world-session boundary clears old-role mutation resync"),
		Network->bSkillBookResyncRequired);
	TestEqual(TEXT("A world-session boundary clears the old request floor"),
		Network->SkillBookResyncRequestIdFloor, static_cast<uint64>(0));
	TestEqual(TEXT("A world-session boundary clears the old revision floor"),
		Network->RequiredSkillBookRevisionAfterMutation, static_cast<uint64>(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMONetworkRuntimeSchemaDispatchTest,
	"GameClient.MMO.Runtime.SchemaDispatchFailClosed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMONetworkRuntimeSchemaDispatchTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo;
	namespace wire_v1 = mmo::skill_event_wire;
	namespace wire_v2 = mmo::skill_event_wire::v2;

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UMMONetworkSubsystem* Network =
		NewObject<UMMONetworkSubsystem>(GameInstance);
	Network->ConnectionState = EMMONetworkState::Connected;
	Network->DesiredRole = UMMONetworkSubsystem::EEndpointRole::Gate;
	Network->bWorldSessionReady = true;

	wire_v2::RuntimeEvent Event;
	Event.base.sequence = 1;
	Event.base.type = wire_v1::RuntimeEventType::Damage;
	Event.base.damage_type = DamageType::Physical;
	Event.base.hit_outcome = wire_v1::HitOutcome::Hit;
	Event.base.occurred_at_ms = 1'000;
	Event.base.source_entity_id = EntityId{10};
	Event.base.source_entity_kind = EntityKind::Player;
	Event.base.target_entity_id = EntityId{20};
	Event.base.target_entity_kind = EntityKind::Monster;
	Event.base.cast_id = CastId{30};
	Event.base.skill_id = SkillId{11001};
	Event.base.skill_level = 1;
	Event.base.attempted_amount = 10.0;
	Event.base.effective_amount = 10.0;
	Event.base.value_after = 90.0;
	wire_v2::RuntimeEventBatch Batch;
	Batch.identity = {40, CharacterId{50}, WorldInstanceId{60}};
	Batch.base_runtime_revision = 1;
	Batch.runtime_revision = 2;
	Batch.first_sequence = 1;
	Batch.latest_sequence = 1;
	Batch.server_timestamp_ms = 1'001;
	Batch.total_event_count = 1;
	Batch.events = {Event};
	std::vector<std::uint8_t> Encoded;
	if (!TestTrue(TEXT("A valid schema-v2 fixture encodes"),
		wire_v2::EncodeRuntimeEventBatch(Batch, Encoded))) return false;
	TArray<uint8> Payload;
	Payload.Append(reinterpret_cast<const uint8*>(Encoded.data()),
		static_cast<int32>(Encoded.size()));
	AddExpectedError(
		TEXT("MMO schema-v2 runtime events arrived before baseline binding."),
		EAutomationExpectedErrorFlags::Exact, 1);
	Network->HandleFrame(wire_v1::CommandRuntimeEvents, Payload, 1.0);
	TestTrue(TEXT("Unbound schema v2 enters an explicit degraded state"),
		Network->IsRuntimeEventRecoveryDegraded());
	TestEqual(TEXT("Schema v2 has a stable fail-closed reason"),
		Network->GetLastError(),
		FString(TEXT("runtime_v2_world_unbound")));
	TestEqual(TEXT("Schema v2 rejection cannot queue a legacy recovery"),
		Network->SendQueue.Num(), 0);

	Network->ResetRuntimeEventRecovery();
	TestTrue(TEXT("A generic recovery reset cannot clear the schema lock"),
		Network->IsRuntimeEventRecoveryDegraded());
	TArray<uint8> MalformedSchemaOne{1, 0};
	Network->HandleFrame(wire_v1::CommandRuntimeEvents,
		MalformedSchemaOne, 1.5);
	TestEqual(TEXT("A later schema-v1 frame cannot escape the schema lock"),
		Network->GetLastError(),
		FString(TEXT("runtime_v2_world_unbound")));
	TestEqual(TEXT("The schema lock cannot queue a v1 recovery"),
		Network->SendQueue.Num(), 0);
	TestTrue(TEXT("Ending the world session clears its schema binding"),
		Network->SetWorldSessionReady(false));
	TestTrue(TEXT("A new ready world session can establish a fresh schema"),
		Network->SetWorldSessionReady(true));
	TestFalse(TEXT("The new world session is not born schema-blocked"),
		Network->IsRuntimeEventRecoveryDegraded());

	TArray<uint8> UnknownSchema{99, 0};
	AddExpectedError(
		TEXT("MMO runtime skill-event schema 99 is not bound; no legacy fallback was attempted."),
		EAutomationExpectedErrorFlags::Exact, 1);
	Network->HandleFrame(wire_v1::CommandRuntimeEvents,
		UnknownSchema, 2.0);
	TestTrue(TEXT("Unknown runtime schema is rejected explicitly"),
		Network->IsRuntimeEventRecoveryDegraded());
	TestEqual(TEXT("Unknown schema has a stable rejection"),
		Network->GetLastError(),
		FString(TEXT("runtime_event_schema_unsupported")));
	TestEqual(TEXT("Unknown schema cannot fall back to legacy recovery"),
		Network->SendQueue.Num(), 0);

	TestTrue(TEXT("Unknown-schema session can be ended"),
		Network->SetWorldSessionReady(false));
	TestTrue(TEXT("A fresh session can test an empty runtime payload"),
		Network->SetWorldSessionReady(true));
	TArray<uint8> EmptyPayload;
	AddExpectedError(
		TEXT("MMO runtime skill-event payload does not contain a schema; no legacy fallback was attempted."),
		EAutomationExpectedErrorFlags::Exact, 1);
	Network->HandleFrame(wire_v1::CommandRuntimeEvents, EmptyPayload, 3.0);
	TestEqual(TEXT("A zero-byte runtime payload fails closed before v1 decode"),
		Network->GetLastError(),
		FString(TEXT("runtime_event_schema_missing")));
	TestEqual(TEXT("A zero-byte runtime payload cannot queue v1 recovery"),
		Network->SendQueue.Num(), 0);

	TestTrue(TEXT("Missing-schema event session can be ended"),
		Network->SetWorldSessionReady(false));
	TestTrue(TEXT("A fresh session can test truncated recovery schema"),
		Network->SetWorldSessionReady(true));
	TArray<uint8> OneBytePayload{1};
	AddExpectedError(
		TEXT("MMO runtime recovery payload does not contain a schema; no legacy fallback was attempted."),
		EAutomationExpectedErrorFlags::Exact, 1);
	Network->HandleFrame(wire_v1::CommandRuntimeRecovery, OneBytePayload, 4.0);
	TestEqual(TEXT("A one-byte recovery payload fails closed before v1 decode"),
		Network->GetLastError(),
		FString(TEXT("runtime_recovery_schema_missing")));
	TestEqual(TEXT("A one-byte recovery payload cannot queue any frame"),
		Network->SendQueue.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMONetworkRuntimeV2BindingTest,
	"GameClient.MMO.Runtime.V2.BindingAndCastGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMONetworkRuntimeV2BindingTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo::skill_event_wire::v2;
	MMORuntimeProjectionTests::FGameInstanceContext Context;
	UMMONetworkSubsystem* Network =
		Context.GameInstance->GetSubsystem<UMMONetworkSubsystem>();
	UMMOCharacterGameplayStateSubsystem* Gameplay =
		Context.GameInstance->GetSubsystem<UMMOCharacterGameplayStateSubsystem>();
	UMMOCombatStateSubsystem* Combat =
		Context.GameInstance->GetSubsystem<UMMOCombatStateSubsystem>();
	if (!TestNotNull(TEXT("Network subsystem exists"), Network)
		|| !TestNotNull(TEXT("Gameplay subsystem exists"), Gameplay)
		|| !TestNotNull(TEXT("Combat subsystem exists"), Combat)) return false;

	Network->ConnectionState = EMMONetworkState::Connected;
	Network->DesiredRole = UMMONetworkSubsystem::EEndpointRole::Gate;
	Network->bWorldSessionReady = true;
	TestTrue(TEXT("Authoritative world context is prepared"),
		Network->PrepareRuntimeV2WorldSession(202, 501));

	mmo::SkillBookState Book;
	Book.character_id = mmo::CharacterId{202};
	Book.revision = 1;
	FString Error;
	TestTrue(TEXT("Matching skill-book baseline is installed"),
		Gameplay->ApplySkillBook(Book, Error));
	mmo::skill_wire::SkillBookWireResult SkillBookResult;
	SkillBookResult.code = mmo::skill_wire::SkillBookResultCode::Success;
	SkillBookResult.request_id = mmo::RequestId{7};
	SkillBookResult.character_id = mmo::CharacterId{202};
	Network->RuntimeV2SkillBookRequestFloor = 7;

	FMMOClientTargetSpec Target;
	Target.Kind = EMMOClientTargetKind::Self;
	TestEqual(TEXT("Casting is blocked before baseline confirmation"),
		Network->RequestSkillCast(11'001, Target), static_cast<int64>(0));
	TestTrue(TEXT("Matching fresh skill book queues BindBaseline"),
		Network->TryBindRuntimeV2FromSkillBook(SkillBookResult, 1.0));
	TestEqual(TEXT("Bind request enters binding state"),
		Network->GetRuntimeStreamState(), EMMORuntimeStreamState::Binding);
	TestTrue(TEXT("Bind request is tracked"),
		Network->bHasPendingRuntimeV2Request);
	TestEqual(TEXT("Initial bind has no client session id"),
		Network->PendingRuntimeV2Request.identity.session_id,
		static_cast<uint64>(0));
	TestEqual(TEXT("Initial bind carries the authoritative character"),
		Network->PendingRuntimeV2Request.identity.character_id.value,
		static_cast<uint64>(202));

	RecoveryResponse Response;
	Response.code = RecoveryResultCode::Success;
	Response.disposition = RecoveryDisposition::BaselineEstablished;
	Response.request_id = Network->PendingRuntimeV2Request.request_id;
	Response.identity = {9'001, mmo::CharacterId{202},
		mmo::WorldInstanceId{501}};
	Response.server_runtime_revision = 1;
	Response.server_timestamp_ms = 2'000;
	const TArray<uint8> Payload =
		MMORuntimeProjectionTests::EncodeRecoveryResponse(Response);
	Network->HandleFrame(mmo::skill_event_wire::CommandRuntimeRecovery,
		Payload, 2.0);
	TestTrue(TEXT("Baseline confirmation makes runtime available"),
		Network->IsRuntimeStreamAvailable());
	TestEqual(TEXT("Combat projection receives revision-one baseline"),
		Combat->GetLastRuntimeRevision(), static_cast<uint64>(1));
	TestTrue(TEXT("Casting can only queue after runtime availability"),
		Network->RequestSkillCast(11'001, Target) > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMONetworkRuntimeV2FragmentTest,
	"GameClient.MMO.Runtime.V2.StrictFragmentAssembly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMONetworkRuntimeV2FragmentTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo::skill_event_wire::v2;
	MMORuntimeProjectionTests::FGameInstanceContext Context;
	UMMONetworkSubsystem* Network =
		Context.GameInstance->GetSubsystem<UMMONetworkSubsystem>();
	UMMOCharacterGameplayStateSubsystem* Gameplay =
		Context.GameInstance->GetSubsystem<UMMOCharacterGameplayStateSubsystem>();
	UMMOCombatStateSubsystem* Combat =
		Context.GameInstance->GetSubsystem<UMMOCombatStateSubsystem>();
	UConfigManager* Config = Context.GameInstance->GetSubsystem<UConfigManager>();
	if (!TestNotNull(TEXT("Network subsystem exists"), Network)
		|| !TestNotNull(TEXT("Gameplay subsystem exists"), Gameplay)
		|| !TestNotNull(TEXT("Combat subsystem exists"), Combat)
		|| !TestNotNull(TEXT("Skill catalog exists"), Config)) return false;

	mmo::skill_wire::SkillBookWireResult Book;
	Book.code = mmo::skill_wire::SkillBookResultCode::Success;
	Book.request_id = mmo::RequestId{1};
	Book.catalog_fingerprint = Config->GetYijianSkillCatalogFingerprint();
	Book.character_id = mmo::CharacterId{202};
	Book.caster_entity_id = mmo::EntityId{202};
	Book.skill_book_revision = 1;
	Book.cooldown_revision = 1;
	Book.server_timestamp_ms = 1'000;
	Book.remaining_skill_energy = 100;
	Book.learned_skills.push_back(
		{mmo::SkillId{11'001}, 2, 500});
	FString Error;
	if (!TestTrue(TEXT("Runtime test skill book applies"),
		Gameplay->ApplySkillBookSnapshot(Book, Book.catalog_fingerprint,
			202, 202, Error))) return false;

	Network->ConnectionState = EMMONetworkState::Connected;
	Network->DesiredRole = UMMONetworkSubsystem::EEndpointRole::Gate;
	Network->bWorldSessionReady = true;
	Network->RuntimeV2CharacterId = 202;
	Network->RuntimeV2WorldInstanceId = 501;
	Network->RuntimeV2Identity =
		{9'001, mmo::CharacterId{202}, mmo::WorldInstanceId{501}};
	TestTrue(TEXT("Runtime revision baseline applies"),
		Combat->EstablishRuntimeV2Baseline(
			Network->RuntimeV2Identity, 1, Error));
	Network->TransitionRuntimeStream(EMMORuntimeStreamState::Available);

	RuntimeEventBatch First;
	First.identity = Network->RuntimeV2Identity;
	First.base_runtime_revision = 1;
	First.runtime_revision = 2;
	First.first_sequence = 1;
	First.latest_sequence = 33;
	First.server_timestamp_ms = 10'000;
	First.fragment_index = 0;
	First.fragment_count = 2;
	First.total_event_count = 33;
	for (uint64 Sequence = 1; Sequence <= 32; ++Sequence)
	{
		First.events.push_back(
			MMORuntimeProjectionTests::MakeCooldownEvent(
				Sequence, 1'000 + static_cast<int64>(Sequence)));
	}
	RuntimeEventBatch Second = First;
	Second.fragment_index = 1;
	Second.events.clear();
	Second.events.push_back(
		MMORuntimeProjectionTests::MakeCooldownEvent(33, 1'033));

	Network->HandleFrame(mmo::skill_event_wire::CommandRuntimeEvents,
		MMORuntimeProjectionTests::EncodeEventBatch(First), 2.0);
	TestEqual(TEXT("A partial transaction blocks casting"),
		Network->GetRuntimeStreamState(), EMMORuntimeStreamState::Recovering);
	TestEqual(TEXT("A partial transaction is not projected"),
		Combat->GetLastEventSequence(), static_cast<int64>(0));
	Network->HandleFrame(mmo::skill_event_wire::CommandRuntimeEvents,
		MMORuntimeProjectionTests::EncodeEventBatch(Second), 2.1);
	TestTrue(TEXT("Strict in-order fragments commit atomically"),
		Network->IsRuntimeStreamAvailable());
	TestEqual(TEXT("The complete transaction advances every event"),
		Combat->GetLastEventSequence(), static_cast<int64>(33));
	TestEqual(TEXT("The complete transaction advances one revision"),
		Combat->GetLastRuntimeRevision(), static_cast<uint64>(2));

	RuntimeEventBatch OutOfOrder = Second;
	OutOfOrder.base_runtime_revision = 2;
	OutOfOrder.runtime_revision = 3;
	OutOfOrder.first_sequence = 34;
	OutOfOrder.latest_sequence = 66;
	OutOfOrder.events.clear();
	OutOfOrder.events.push_back(
		MMORuntimeProjectionTests::MakeCooldownEvent(66, 2'066));
	Network->HandleFrame(mmo::skill_event_wire::CommandRuntimeEvents,
		MMORuntimeProjectionTests::EncodeEventBatch(OutOfOrder), 3.0);
	TestEqual(TEXT("Out-of-order fragment starts fail-closed recovery"),
		Network->GetRuntimeStreamState(), EMMORuntimeStreamState::Recovering);
	TestTrue(TEXT("Gap recovery request is tracked"),
		Network->bHasPendingRuntimeV2Request);
	TestEqual(TEXT("Recovery keeps the last committed sequence"),
		Network->PendingRuntimeV2Request.last_applied_sequence,
		static_cast<uint64>(33));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMONetworkRuntimeV2BarrierTest,
	"GameClient.MMO.Runtime.V2.FullResyncBarrier",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMONetworkRuntimeV2BarrierTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo::skill_event_wire::v2;
	MMORuntimeProjectionTests::FGameInstanceContext Context;
	UMMONetworkSubsystem* Network =
		Context.GameInstance->GetSubsystem<UMMONetworkSubsystem>();
	UMMOCharacterGameplayStateSubsystem* Gameplay =
		Context.GameInstance->GetSubsystem<UMMOCharacterGameplayStateSubsystem>();
	UMMOCombatStateSubsystem* Combat =
		Context.GameInstance->GetSubsystem<UMMOCombatStateSubsystem>();
	if (!TestNotNull(TEXT("Network subsystem exists"), Network)
		|| !TestNotNull(TEXT("Gameplay subsystem exists"), Gameplay)
		|| !TestNotNull(TEXT("Combat subsystem exists"), Combat)) return false;

	Network->ConnectionState = EMMONetworkState::Connected;
	Network->DesiredRole = UMMONetworkSubsystem::EEndpointRole::Gate;
	Network->bWorldSessionReady = true;
	Network->RuntimeV2CharacterId = 202;
	Network->RuntimeV2WorldInstanceId = 501;
	Network->RuntimeV2Identity =
		{9'001, mmo::CharacterId{202}, mmo::WorldInstanceId{501}};
	mmo::SkillBookState Book;
	Book.character_id = mmo::CharacterId{202};
	Book.revision = 1;
	FString Error;
	TestTrue(TEXT("Barrier test skill book applies"),
		Gameplay->ApplySkillBook(Book, Error));
	TestTrue(TEXT("Barrier test baseline applies"),
		Combat->EstablishRuntimeV2Baseline(
			Network->RuntimeV2Identity, 1, Error));
	Network->TransitionRuntimeStream(EMMORuntimeStreamState::Available);
	TestTrue(TEXT("A gap recovery request is queued"),
		Network->QueueRuntimeV2RecoveryRequest(
			RecoveryOperation::RecoverGap, 0, 1.0));

	RecoveryResponse Barrier;
	Barrier.code = RecoveryResultCode::FullResyncRequired;
	Barrier.disposition = RecoveryDisposition::FullResyncBarrier;
	Barrier.resync_scope = RecoveryResyncScope::WorldSession;
	Barrier.request_id = Network->PendingRuntimeV2Request.request_id;
	Barrier.identity = Network->RuntimeV2Identity;
	Barrier.server_timestamp_ms = 2'000;
	Barrier.barrier_id = 77;
	Network->HandleFrame(mmo::skill_event_wire::CommandRuntimeRecovery,
		MMORuntimeProjectionTests::EncodeRecoveryResponse(Barrier), 2.0);
	TestEqual(TEXT("Full resync enters an explicit barrier"),
		Network->GetRuntimeStreamState(),
		EMMORuntimeStreamState::BarrierBlocked);
	TestEqual(TEXT("Barrier token is retained for one fresh bind"),
		Network->RuntimeV2BarrierId, static_cast<uint64>(77));
	TestEqual(TEXT("Barrier clears the old runtime revision"),
		Combat->GetLastRuntimeRevision(), static_cast<uint64>(0));
	TestFalse(TEXT("A skill-book refresh alone cannot satisfy a world barrier"),
		Network->bRuntimeV2AwaitingSkillBook);
	TestEqual(TEXT("Barrier does not queue an unsafe partial resync"),
		Network->RuntimeV2SkillBookRequestFloor, static_cast<uint64>(0));

	FMMOClientTargetSpec Target;
	Target.Kind = EMMOClientTargetKind::Self;
	TestEqual(TEXT("Barrier blocks skill casts"),
		Network->RequestSkillCast(11'001, Target), static_cast<int64>(0));

	TestTrue(TEXT("Explicitly ending the world clears the blocked stream"),
		Network->SetWorldSessionReady(false));
	TestEqual(TEXT("A world-session boundary returns to unbound"),
		Network->GetRuntimeStreamState(), EMMORuntimeStreamState::Unbound);
	TestTrue(TEXT("A new ready world can prepare a fresh baseline"),
		Network->SetWorldSessionReady(true)
		&& Network->PrepareRuntimeV2WorldSession(202, 501));
	TestFalse(TEXT("A rebuilt world is still blocked until its new bind succeeds"),
		Network->IsRuntimeStreamAvailable());

	{
		MMORuntimeProjectionTests::FGameInstanceContext BindContext;
		UMMONetworkSubsystem* BindNetwork =
			BindContext.GameInstance->GetSubsystem<UMMONetworkSubsystem>();
		if (!TestNotNull(TEXT("Bind-barrier network subsystem exists"),
			BindNetwork)) return false;
		BindNetwork->ConnectionState = EMMONetworkState::Connected;
		BindNetwork->DesiredRole = UMMONetworkSubsystem::EEndpointRole::Gate;
		BindNetwork->bWorldSessionReady = true;
		TestTrue(TEXT("Bind-barrier world context is prepared"),
			BindNetwork->PrepareRuntimeV2WorldSession(202, 501));
		TestTrue(TEXT("A baseline Bind request is queued"),
			BindNetwork->QueueRuntimeV2RecoveryRequest(
				RecoveryOperation::BindBaseline, 0, 1.0));
		RecoveryResponse BindBarrier;
		BindBarrier.code = RecoveryResultCode::FullResyncRequired;
		BindBarrier.disposition = RecoveryDisposition::FullResyncBarrier;
		BindBarrier.resync_scope = RecoveryResyncScope::WorldSession;
		BindBarrier.request_id =
			BindNetwork->PendingRuntimeV2Request.request_id;
		BindBarrier.identity = {9'002, mmo::CharacterId{202},
			mmo::WorldInstanceId{501}};
		BindBarrier.server_timestamp_ms = 2'000;
		BindBarrier.barrier_id = 88;
		BindNetwork->HandleFrame(
			mmo::skill_event_wire::CommandRuntimeRecovery,
			MMORuntimeProjectionTests::EncodeRecoveryResponse(BindBarrier), 2.0);
		TestEqual(TEXT("A post-event Bind response enters the same explicit barrier"),
			BindNetwork->GetRuntimeStreamState(),
			EMMORuntimeStreamState::BarrierBlocked);
		TestEqual(TEXT("The Bind barrier token is retained"),
			BindNetwork->RuntimeV2BarrierId, static_cast<uint64>(88));
		TestFalse(TEXT("The Bind barrier clears pending recovery state"),
			BindNetwork->bHasPendingRuntimeV2Request);
	}
	return true;
}

#endif
