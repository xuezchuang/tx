#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Runtime/MMOClientBusinessSubsystem.h"
#include "MMO/Runtime/MMOClientCommandSubsystem.h"
#include "MMO/Runtime/MMOClientEventRouterSubsystem.h"
#include "Network/MMONetworkSubsystem.h"

#include "Engine/GameInstance.h"
#include "HAL/PlatformProcess.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MMOClientBusinessTests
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
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientBusinessRuntimeTest,
	"GameClient.MMO.Business.RuntimeAndOperations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientBusinessRuntimeTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	MMOClientBusinessTests::FGameInstanceContext Context;
	UMMOClientBusinessSubsystem* Runtime =
		Context.GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>();
	if (!TestNotNull(TEXT("Business runtime is created"), Runtime)) return false;

	TestTrue(TEXT("Built-in world feature is registered"),
		Runtime->HasFeature(FMMOClientFeatureIds::World));
	FString Error;
	TestEqual(TEXT("World operation is rejected while offline"),
		Runtime->BeginOperation(FMMOClientFeatureIds::World,
			TEXT("Test.Offline"), {}, 1.0f, true, Error),
		static_cast<int64>(0));
	TestEqual(TEXT("Offline scope rejection has a stable reason"), Error,
		FString(TEXT("feature_session_scope_not_ready")));
	TestTrue(TEXT("Runtime can enter standalone mode while offline"),
		Runtime->SetRuntimeMode(EMMOClientRuntimeMode::Standalone, Error));
	TestTrue(TEXT("Authentication phase starts"),
		Runtime->NotifyAuthenticationStarted(Error));
	TestTrue(TEXT("Account context enters character select"),
		Runtime->NotifyAccountAuthenticated(101, Error));
	TestFalse(TEXT("A zero world instance cannot start world entry"),
		Runtime->BeginWorldEntry(202, 0, Error));
	TestEqual(TEXT("A missing authority world id has a stable rejection"), Error,
		FString(TEXT("world_entry_context_invalid")));
	TestTrue(TEXT("Character entry starts loading"),
		Runtime->BeginWorldEntry(202, 303, Error));
	TestTrue(TEXT("Standalone world becomes ready"),
		Runtime->NotifyWorldReady(404, Error));
	TestEqual(TEXT("Runtime reaches InWorld"), Runtime->GetSessionPhase(),
		EMMOClientSessionPhase::InWorld);

	const int64 FirstOperation = Runtime->BeginOperation(
		FMMOClientFeatureIds::World, TEXT("Test.Action"), TEXT("same"),
		1.0f, false, Error);
	const int64 DuplicateOperation = Runtime->BeginOperation(
		FMMOClientFeatureIds::World, TEXT("Test.Action"), TEXT("same"),
		1.0f, false, Error);
	TestTrue(TEXT("Operation handle is allocated"), FirstOperation > 0);
	TestEqual(TEXT("Duplicate UI action reuses its active handle"),
		DuplicateOperation, FirstOperation);
	TestTrue(TEXT("Operation moves to dispatch"),
		Runtime->MarkOperationDispatching(FirstOperation));
	TestTrue(TEXT("Operation waits for server"),
		Runtime->MarkOperationAwaitingServer(FirstOperation));
	TestTrue(TEXT("Operation completes"),
		Runtime->CompleteOperation(FirstOperation, 55));
	FMMOClientOperation Completed;
	TestTrue(TEXT("Completed operation remains queryable"),
		Runtime->GetOperation(FirstOperation, Completed));
	TestEqual(TEXT("Completed operation has terminal status"), Completed.Status,
		EMMOClientOperationStatus::Succeeded);
	TestEqual(TEXT("Authoritative revision is retained"),
		Completed.AuthoritativeRevision, static_cast<int64>(55));

	const int64 TimeoutOperation = Runtime->BeginOperation(
		FMMOClientFeatureIds::World, TEXT("Test.Timeout"), {},
		0.1f, true, Error);
	FPlatformProcess::SleepNoStats(0.12f);
	Runtime->Tick(0.0f);
	FMMOClientOperation TimedOut;
	TestTrue(TEXT("Timed out operation remains queryable"),
		Runtime->GetOperation(TimeoutOperation, TimedOut));
	TestEqual(TEXT("Operation deadlines produce a timeout state"), TimedOut.Status,
		EMMOClientOperationStatus::TimedOut);

	int64 ReentrantOperationId = -1;
	int64 CharacterOperation = 0;
	bool bReentrantCompletionSucceeded = false;
	FString ReentrantError;
	const FName ReentrantFeature(TEXT("Test.ReentrantReset"));
	TestTrue(TEXT("Reset test feature registers"), Runtime->RegisterNativeFeature(
		ReentrantFeature, EMMOClientFeatureScope::World, {},
		FSimpleDelegate::CreateLambda([&]()
		{
			ReentrantOperationId = Runtime->BeginOperation(
				ReentrantFeature, TEXT("ShouldNotDispatch"), {},
				1.0f, true, ReentrantError);
			bReentrantCompletionSucceeded =
				Runtime->CompleteOperation(CharacterOperation);
		}), Error));
	const int64 RegistryProtectedOperation = Runtime->BeginOperation(
		ReentrantFeature, TEXT("RegistryCallback.Protected"), {},
		1.0f, true, Error);
	TestTrue(TEXT("Registry callback transition fixture starts"),
		RegistryProtectedOperation > 0);
	Runtime->bFeatureRegistryCallbackActive = true;
	const int64 RegistryCallbackOperation = Runtime->BeginOperation(
		ReentrantFeature, TEXT("RegistryCallback.Dispatch"), {},
		1.0f, true, Error);
	TestEqual(TEXT("Feature registry callbacks cannot create orphan operations"),
		RegistryCallbackOperation, static_cast<int64>(0));
	TestEqual(TEXT("Registry callback operation rejection has a stable reason"),
		Error, FString(TEXT("feature_registry_callback_active")));
	TestFalse(TEXT("Feature status cannot be nested inside a registry callback"),
		Runtime->SetFeatureStatus(ReentrantFeature,
			EMMOClientFeatureStatus::Degraded, TEXT("nested_status_change")));
	TestFalse(TEXT("Registry callbacks cannot complete another feature operation"),
		Runtime->CompleteOperation(RegistryProtectedOperation));
	Runtime->bFeatureRegistryCallbackActive = false;
	TestTrue(TEXT("Registry transition fixture cleans up after the guard"),
		Runtime->CancelOperation(RegistryProtectedOperation));
	CharacterOperation = Runtime->BeginOperation(
		FMMOClientFeatureIds::Gameplay, TEXT("Character.PendingAcrossWorldReset"),
		{}, 1.0f, true, Error);
	TestTrue(TEXT("Character operation starts before world reset"),
		CharacterOperation > 0);
	Runtime->ResetFeaturesFromScope(
		EMMOClientFeatureScope::World, EMMOClientResetReason::Manual);
	TestEqual(TEXT("Reset callbacks cannot create re-entrant operations"),
		ReentrantOperationId, static_cast<int64>(0));
	TestEqual(TEXT("Re-entrant rejection has a stable reason"),
		ReentrantError, FString(TEXT("session_reset_in_progress")));
	TestFalse(TEXT("Old-epoch operation cannot complete from a reset callback"),
		bReentrantCompletionSucceeded);
	FMMOClientOperation InvalidatedCharacterOperation;
	TestTrue(TEXT("Old-epoch character operation remains queryable"),
		Runtime->GetOperation(CharacterOperation, InvalidatedCharacterOperation));
	TestTrue(TEXT("A global epoch change terminates every active operation"),
		InvalidatedCharacterOperation.IsTerminal());
	TestEqual(TEXT("World reset returns to a coherent selection boundary"),
		Runtime->GetSessionPhase(), EMMOClientSessionPhase::CharacterSelect);
	TestEqual(TEXT("World-only reset preserves the selected character"),
		Runtime->GetSessionContext().CharacterId, static_cast<int64>(202));
	TestTrue(TEXT("World can be entered again after a projection reset"),
		Runtime->BeginWorldEntry(202, 304, Error));
	TestTrue(TEXT("Re-entered standalone world becomes ready"),
		Runtime->NotifyWorldReady(405, Error));

	const int64 EpochBeforeLeave = Runtime->GetSessionEpoch();
	TestTrue(TEXT("Leave world succeeds"), Runtime->LeaveWorld(Error));
	TestTrue(TEXT("Leaving world advances the session epoch"),
		Runtime->GetSessionEpoch() > EpochBeforeLeave);
	TestEqual(TEXT("Leave world returns to character select"), Runtime->GetSessionPhase(),
		EMMOClientSessionPhase::CharacterSelect);
	TestTrue(TEXT("Reset test feature is removed before captured callback state expires"),
		Runtime->UnregisterFeature(ReentrantFeature));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientBusinessWorldDescriptorTest,
	"GameClient.MMO.Business.AuthoritativeWorldDescriptor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientBusinessWorldDescriptorTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	MMOClientBusinessTests::FGameInstanceContext Context;
	UMMOClientBusinessSubsystem* Runtime =
		Context.GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>();
	UMMONetworkSubsystem* Network =
		Context.GameInstance->GetSubsystem<UMMONetworkSubsystem>();
	if (!TestNotNull(TEXT("Business runtime exists"), Runtime)
		|| !TestNotNull(TEXT("Network runtime exists"), Network)) return false;

	Network->ConnectionState = EMMONetworkState::Connected;
	Network->DesiredRole = UMMONetworkSubsystem::EEndpointRole::Gate;
	FString Error;
	if (!TestTrue(TEXT("Online account reaches character selection"),
		Runtime->NotifyAuthenticationStarted(Error)
		&& Runtime->NotifyAccountAuthenticated(101, Error))) return false;

	mmo::world_session_wire::WorldSessionDescriptor Descriptor;
	Descriptor.account_id = mmo::AccountId{101};
	Descriptor.character_id = mmo::CharacterId{202};
	Descriptor.entity_id = mmo::EntityId{202};
	Descriptor.world_instance_id = mmo::WorldInstanceId{4'294'967'297ULL};
	Descriptor.server_id = 13;
	Descriptor.map_id = 7;
	Descriptor.layer = -1;
	Descriptor.issued_at_ms = 9'876;
	Network->OnWorldSessionDescriptorReceived.Broadcast(Descriptor);
	const FMMOClientSessionContext Session = Runtime->GetSessionContext();
	TestEqual(TEXT("Descriptor completes native world entry"), Session.Phase,
		EMMOClientSessionPhase::InWorld);
	TestEqual(TEXT("Descriptor supplies authoritative character"),
		Session.CharacterId, static_cast<int64>(202));
	TestEqual(TEXT("Descriptor supplies authoritative entity"),
		Session.EntityId, static_cast<int64>(202));
	TestEqual(TEXT("Descriptor supplies opaque world instance"),
		Session.WorldInstanceId, static_cast<int64>(4'294'967'297ULL));
	TestEqual(TEXT("Descriptor supplies Game server id"), Session.ServerId, 13);
	TestTrue(TEXT("Descriptor establishes a ready transport world"),
		Network->IsWorldSessionReady());
	TestEqual(TEXT("World entry queues one character-bootstrap request"),
		Network->SendQueue.Num(), 1);

	Network->OnWorldSessionDescriptorReceived.Broadcast(Descriptor);
	TestEqual(TEXT("An identical descriptor is idempotent"),
		Network->SendQueue.Num(), 1);

	const int64 EpochBeforeBarrierReentry = Runtime->GetSessionEpoch();
	const int32 QueueBeforeBarrierReentry = Network->SendQueue.Num();
	Network->RuntimeStreamState = EMMORuntimeStreamState::BarrierBlocked;
	++Descriptor.issued_at_ms;
	Network->OnWorldSessionDescriptorReceived.Broadcast(Descriptor);
	TestEqual(TEXT("A fresh descriptor rebuilds a blocked public world"),
		Runtime->GetSessionPhase(), EMMOClientSessionPhase::InWorld);
	TestEqual(TEXT("Barrier rebuild advances the world session epoch"),
		Runtime->GetSessionEpoch(), EpochBeforeBarrierReentry + 1);
	TestEqual(TEXT("Barrier rebuild queues a fresh character bootstrap"),
		Network->SendQueue.Num(), QueueBeforeBarrierReentry + 1);

	Network->RuntimeStreamState = EMMORuntimeStreamState::BarrierBlocked;
	const int64 EpochBeforeStaleDescriptor = Runtime->GetSessionEpoch();
	const int32 QueueBeforeStaleDescriptor = Network->SendQueue.Num();
	AddExpectedError(
		TEXT("Rejected a stale MMO world-session rebuild descriptor."),
		EAutomationExpectedErrorFlags::Exact, 1);
	Network->OnWorldSessionDescriptorReceived.Broadcast(Descriptor);
	TestEqual(TEXT("A stale rebuild descriptor preserves the epoch"),
		Runtime->GetSessionEpoch(), EpochBeforeStaleDescriptor);
	TestEqual(TEXT("A stale rebuild descriptor queues no requests"),
		Network->SendQueue.Num(), QueueBeforeStaleDescriptor);

	Descriptor.account_id = mmo::AccountId{999};
	AddExpectedError(
		TEXT("Rejected an MMO world-session descriptor for another account."),
		EAutomationExpectedErrorFlags::Exact, 1);
	Network->OnWorldSessionDescriptorReceived.Broadcast(Descriptor);
	TestEqual(TEXT("A different account cannot replace the active world"),
		Runtime->GetSessionContext().AccountId, static_cast<int64>(101));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientCommandGatewayTest,
	"GameClient.MMO.Business.CommandGateway",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientCommandGatewayTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	MMOClientBusinessTests::FGameInstanceContext Context;
	UMMOClientCommandSubsystem* Commands =
		Context.GameInstance->GetSubsystem<UMMOClientCommandSubsystem>();
	UMMOClientBusinessSubsystem* Runtime =
		Context.GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>();
	if (!TestNotNull(TEXT("Command gateway exists"), Commands)
		|| !TestNotNull(TEXT("Business runtime exists"), Runtime)) return false;
	FString Error;
	if (!TestTrue(TEXT("Command test enters a standalone world"),
		Runtime->SetRuntimeMode(EMMOClientRuntimeMode::Standalone, Error)
		&& Runtime->NotifyAuthenticationStarted(Error)
		&& Runtime->NotifyAccountAuthenticated(101, Error)
		&& Runtime->BeginWorldEntry(202, 1, Error)
		&& Runtime->NotifyWorldReady(303, Error))) return false;

	int32 DispatchCount = 0;
	const FMMOClientCommandHandler Handler = FMMOClientCommandHandler::CreateLambda(
		[&DispatchCount](const FMMOClientCommandEnvelope& Envelope, FMMOClientError&)
		{
			const FMMOClientNpcInteractionIntent* Intent =
				Envelope.Payload.GetPtr<FMMOClientNpcInteractionIntent>();
			if (!Intent || Intent->NpcEntityId != 7001
				|| Intent->ClientOperationId != Envelope.OperationId)
			{
				return EMMOClientCommandDispatchResult::Rejected;
			}
			++DispatchCount;
			return EMMOClientCommandDispatchResult::AwaitingServer;
		});
	TestTrue(TEXT("Typed command handler registers"),
		Commands->RegisterCommandHandler(
			FMMOClientFeatureIds::World,
			FMMOClientCommandNames::InteractNpc,
			FMMOClientNpcInteractionIntent::StaticStruct(),
			Context.GameInstance, Handler, Error));
	TestFalse(TEXT("Duplicate command handler is rejected"),
		Commands->RegisterCommandHandler(
			FMMOClientFeatureIds::World,
			FMMOClientCommandNames::InteractNpc,
			FMMOClientNpcInteractionIntent::StaticStruct(),
			Context.GameInstance, Handler, Error));

	FMMOClientNpcInteractionIntent Intent;
	Intent.NpcEntityId = 7001;
	const int64 OperationId = Commands->SubmitCommand(
		FMMOClientFeatureIds::World,
		FMMOClientCommandNames::InteractNpc,
		FInstancedStruct::Make(Intent), TEXT("npc:7001"),
		1.0f, false, Error);
	TestTrue(TEXT("Registered command produces an operation"), OperationId > 0);
	TestEqual(TEXT("Registered handler executes once"), DispatchCount, 1);
	FMMOClientOperation Pending;
	TestTrue(TEXT("Pending command operation is queryable"),
		Runtime->GetOperation(OperationId, Pending));
	TestEqual(TEXT("Async handler moves operation to AwaitingServer"), Pending.Status,
		EMMOClientOperationStatus::AwaitingServer);
	TestTrue(TEXT("Adapter can complete command"),
		Commands->CompleteCommand(OperationId, 12));

	TestEqual(TEXT("Missing handler cannot report false success"),
		Commands->SubmitCommand(
			FMMOClientFeatureIds::World, TEXT("Missing.Command"),
			FInstancedStruct::Make(Intent), {}, 1.0f, true, Error),
		static_cast<int64>(0));
	TestEqual(TEXT("Missing handler exposes a stable reason"),
		Error, FString(TEXT("command_handler_missing")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientEventRouterTest,
	"GameClient.MMO.Business.EventRouter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientEventRouterTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	MMOClientBusinessTests::FGameInstanceContext Context;
	UMMOClientEventRouterSubsystem* Router =
		Context.GameInstance->GetSubsystem<UMMOClientEventRouterSubsystem>();
	UMMOClientBusinessSubsystem* Runtime =
		Context.GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>();
	if (!TestNotNull(TEXT("Event router exists"), Router)
		|| !TestNotNull(TEXT("Business runtime exists"), Runtime)) return false;

	int32 ApplyCount = 0;
	EMMOClientApplyResult NextResult = EMMOClientApplyResult::Applied;
	bool bResetInsideReducer = false;
	const FMMOClientEventReducer Reducer = FMMOClientEventReducer::CreateLambda(
		[&ApplyCount, &NextResult, &bResetInsideReducer, Runtime](
			const FMMOClientEventEnvelope& Envelope, FMMOClientError&)
		{
			if (!Envelope.Payload.GetPtr<FMMOClientNpcInteractionIntent>())
			{
				return EMMOClientApplyResult::Invalid;
			}
			++ApplyCount;
			if (bResetInsideReducer)
			{
				Runtime->ResetFeaturesFromScope(
					EMMOClientFeatureScope::World, EMMOClientResetReason::Manual);
			}
			return NextResult;
		});
	FString RegistrationError;
	const FName EventType(TEXT("World.NpcUpdated"));
	TestTrue(TEXT("Typed reducer registers"), Router->RegisterReducer(
		FMMOClientFeatureIds::World, EventType,
		FMMOClientNpcInteractionIntent::StaticStruct(),
		Context.GameInstance, Reducer, RegistrationError));

	FMMOClientNpcInteractionIntent Payload;
	Payload.NpcEntityId = 9001;
	FMMOClientEventEnvelope Envelope;
	Envelope.FeatureId = FMMOClientFeatureIds::World;
	Envelope.EventType = EventType;
	Envelope.SessionEpoch = Runtime->GetSessionEpoch();
	Envelope.Sequence = 1;
	Envelope.AggregateId = 9001;
	Envelope.Revision = 1;
	Envelope.Payload = FInstancedStruct::Make(Payload);
	FMMOClientError Error;
	EMMOClientApplyResult Result = EMMOClientApplyResult::Invalid;
	TestTrue(TEXT("Current-epoch event reaches reducer"),
		Router->RouteEvent(Envelope, Error, Result));
	TestEqual(TEXT("Reducer result is retained"), Result,
		EMMOClientApplyResult::Applied);
	TestEqual(TEXT("Reducer executes once"), ApplyCount, 1);

	Envelope.SessionEpoch -= 1;
	TestFalse(TEXT("Stale epoch is rejected before mutation"),
		Router->RouteEvent(Envelope, Error, Result));
	TestEqual(TEXT("Stale event has explicit result"), Result,
		EMMOClientApplyResult::Stale);
	TestEqual(TEXT("Stale event does not execute reducer"), ApplyCount, 1);

	Envelope.SessionEpoch = Runtime->GetSessionEpoch();
	NextResult = EMMOClientApplyResult::NeedsResync;
	TestFalse(TEXT("Reducer can request resynchronization"),
		Router->RouteEvent(Envelope, Error, Result));
	FMMOClientFeatureState WorldFeature;
	TestTrue(TEXT("World feature remains queryable"),
		Runtime->GetFeatureState(FMMOClientFeatureIds::World, WorldFeature));
	TestEqual(TEXT("Resync request marks feature degraded"), WorldFeature.Status,
		EMMOClientFeatureStatus::Degraded);
	const int32 ApplyCountBeforeBlockedEvent = ApplyCount;
	TestFalse(TEXT("Degraded feature blocks ordinary incremental events"),
		Router->RouteEvent(Envelope, Error, Result));
	TestEqual(TEXT("Blocked degraded event does not execute reducer"),
		ApplyCount, ApplyCountBeforeBlockedEvent);
	TestTrue(TEXT("World feature can become ready for a full resync"),
		Runtime->SetFeatureStatus(FMMOClientFeatureIds::World,
			EMMOClientFeatureStatus::Ready));
	Envelope.SessionEpoch = Runtime->GetSessionEpoch();
	bResetInsideReducer = true;
	NextResult = EMMOClientApplyResult::NeedsResync;
	TestFalse(TEXT("Reducer result becomes stale if its callback resets the session"),
		Router->RouteEvent(Envelope, Error, Result));
	TestEqual(TEXT("Post-reducer epoch change is reported as stale"), Result,
		EMMOClientApplyResult::Stale);
	TestTrue(TEXT("Reset during reduce does not degrade the new session feature"),
		Runtime->GetFeatureState(FMMOClientFeatureIds::World, WorldFeature));
	TestEqual(TEXT("New session world feature remains ready"), WorldFeature.Status,
		EMMOClientFeatureStatus::Ready);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientBusinessTransportLifecycleTest,
	"GameClient.MMO.Business.TransportLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientBusinessTransportLifecycleTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	MMOClientBusinessTests::FGameInstanceContext Context;
	UMMOClientBusinessSubsystem* Runtime =
		Context.GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>();
	if (!TestNotNull(TEXT("Business runtime exists"), Runtime)) return false;

	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Disconnected, EMMONetworkState::Connecting);
	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Connecting, EMMONetworkState::Handshaking);
	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Handshaking, EMMONetworkState::Connected);
	FString Error;
	TestTrue(TEXT("Login endpoint authenticates account"),
		Runtime->NotifyAccountAuthenticated(101, Error));
	TestTrue(TEXT("Account can be replaced while remaining in character select"),
		Runtime->NotifyAccountAuthenticated(202, Error));
	TestEqual(TEXT("Same-phase account replacement publishes the new context"),
		Runtime->LastBroadcastSessionContext.AccountId, static_cast<int64>(202));
	Runtime->Session.ServerId = 11;
	Runtime->TransitionSession(EMMOClientSessionPhase::CharacterSelect);
	TestEqual(TEXT("Same-phase server update publishes the new context"),
		Runtime->LastBroadcastSessionContext.ServerId, 11);
	const int64 LoginEpoch = Runtime->GetSessionEpoch();

	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Connected, EMMONetworkState::Resolving);
	TestEqual(TEXT("Planned Login-to-Gate handoff preserves account"),
		Runtime->GetSessionContext().AccountId, static_cast<int64>(202));
	TestEqual(TEXT("Planned endpoint handoff preserves epoch"),
		Runtime->GetSessionEpoch(), LoginEpoch);
	TestEqual(TEXT("Endpoint handoff clears transport-bound server id"),
		Runtime->GetSessionContext().ServerId, 0);

	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Resolving, EMMONetworkState::Handshaking);
	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Handshaking, EMMONetworkState::Connected);
	TestTrue(TEXT("Gate endpoint restores account context"),
		Runtime->NotifyAccountAuthenticated(202, Error));
	Runtime->Session.CharacterId = 202;
	Runtime->Session.EntityId = 303;
	Runtime->Session.WorldInstanceId = 404;
	Runtime->Session.ServerId = 22;
	Runtime->Session.Phase = EMMOClientSessionPhase::InWorld;
	const int64 WorldEpoch = Runtime->GetSessionEpoch();

	Runtime->bSessionCallbackActive = true;
	TestFalse(TEXT("Session observers cannot start a nested transition"),
		Runtime->NotifyAuthenticationStarted(Error));
	TestEqual(TEXT("Nested session transition rejection has a stable reason"),
		Error, FString(TEXT("session_callback_active")));
	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Connected, EMMONetworkState::Backoff);
	TestEqual(TEXT("Network transition is deferred during a session callback"),
		Runtime->GetSessionPhase(), EMMOClientSessionPhase::InWorld);
	TestTrue(TEXT("Deferred network transition is retained"),
		Runtime->bHasPendingNetworkStateChange);
	Runtime->bSessionCallbackActive = false;
	Runtime->Tick(0.0f);
	const FMMOClientSessionContext Reconnecting = Runtime->GetSessionContext();
	TestEqual(TEXT("Unexpected disconnect enters reconnecting"),
		Reconnecting.Phase, EMMOClientSessionPhase::Reconnecting);
	TestTrue(TEXT("Unexpected disconnect advances epoch"),
		Reconnecting.SessionEpoch > WorldEpoch);
	TestEqual(TEXT("Unexpected disconnect clears account"),
		Reconnecting.AccountId, static_cast<int64>(0));
	TestEqual(TEXT("Unexpected disconnect clears character"),
		Reconnecting.CharacterId, static_cast<int64>(0));
	TestEqual(TEXT("Unexpected disconnect clears server id"),
		Reconnecting.ServerId, 0);

	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Backoff, EMMONetworkState::Resolving);
	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Resolving, EMMONetworkState::Handshaking);
	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Handshaking, EMMONetworkState::Connected);
	TestTrue(TEXT("Reconnected account can authenticate"),
		Runtime->NotifyAccountAuthenticated(202, Error));
	Runtime->EndSession();
	const int64 LogoutEpoch = Runtime->GetSessionEpoch();
	Runtime->EndSession();
	TestEqual(TEXT("Repeated EndSession is idempotent"),
		Runtime->GetSessionEpoch(), LogoutEpoch);
	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Connected, EMMONetworkState::Closing);
	Runtime->HandleNetworkStateChanged(
		EMMONetworkState::Closing, EMMONetworkState::Disconnected);
	TestEqual(TEXT("Logout followed by disconnect does not reset twice"),
		Runtime->GetSessionEpoch(), LogoutEpoch);
	TestEqual(TEXT("Manual disconnect finishes offline"),
		Runtime->GetSessionPhase(), EMMOClientSessionPhase::Offline);
	return true;
}

#endif
