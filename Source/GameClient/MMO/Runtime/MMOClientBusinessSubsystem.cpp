#include "MMO/Runtime/MMOClientBusinessSubsystem.h"

#include "MMO/MMOCharacterGameplayStateSubsystem.h"
#include "MMO/MMOClientCommunityStateSubsystem.h"
#include "MMO/MMOClientEconomyStateSubsystem.h"
#include "MMO/MMOClientMovementStateSubsystem.h"
#include "MMO/MMOClientSocialStateSubsystem.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientTargetingSubsystem.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "MMO/Runtime/MMOClientBusinessSettings.h"
#include "MMO/Runtime/MMOClientFeature.h"
#include "Network/MMONetworkSubsystem.h"

#include "Algo/AllOf.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"

DEFINE_LOG_CATEGORY_STATIC(LogMMOClientBusiness, Log, All);

namespace MMOClientBusinessPrivate
{
	FMMOClientError MakeSessionError(FName ReasonKey, bool bRetryable)
	{
		FMMOClientError Error;
		Error.Category = EMMOClientErrorCategory::Session;
		Error.ReasonKey = ReasonKey;
		Error.bRetryable = bRetryable;
		Error.DebugMessage = FString::Printf(TEXT("MMO client session reset: %s"), *ReasonKey.ToString());
		return Error;
	}
}

UMMOClientBusinessSubsystem::UMMOClientBusinessSubsystem()
	: FTickableGameObject(ETickableTickType::Never)
{
}

void UMMOClientBusinessSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bInitialized = true;
	Session.Mode = GetDefault<UMMOClientBusinessSettings>()->DefaultRuntimeMode;
	Session.Phase = EMMOClientSessionPhase::Offline;
	Session.SessionEpoch = 1;
	LastBroadcastSessionContext = Session;

	InitializeBuiltInFeatures(Collection);
	InitializeConfiguredFeatures();

	Collection.InitializeDependency<UMMONetworkSubsystem>();
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		NetworkSubsystem = GameInstance->GetSubsystem<UMMONetworkSubsystem>();
		if (UMMONetworkSubsystem* Network = NetworkSubsystem.Get())
		{
			NetworkStateChangedHandle = Network->OnStateChanged.AddUObject(
				this, &UMMOClientBusinessSubsystem::HandleNetworkStateChanged);
			CharacterBootstrapHandle =
				Network->OnCharacterBootstrapReceived.AddUObject(
					this,
					&UMMOClientBusinessSubsystem::HandleCharacterBootstrap);
			WorldSessionDescriptorHandle =
				Network->OnWorldSessionDescriptorReceived.AddUObject(
					this,
					&UMMOClientBusinessSubsystem::HandleWorldSessionDescriptor);
		}
	}

	SetTickableTickType(ETickableTickType::Conditional);
}

void UMMOClientBusinessSubsystem::Deinitialize()
{
	if (!bInitialized)
	{
		Super::Deinitialize();
		return;
	}

	TransitionSessionForReset(EMMOClientSessionPhase::ShuttingDown);
	InvalidateSession(EMMOClientFeatureScope::Application, EMMOClientResetReason::Shutdown);

	if (UMMONetworkSubsystem* Network = NetworkSubsystem.Get())
	{
		Network->OnStateChanged.Remove(NetworkStateChangedHandle);
		Network->OnCharacterBootstrapReceived.Remove(
			CharacterBootstrapHandle);
		Network->OnWorldSessionDescriptorReceived.Remove(
			WorldSessionDescriptorHandle);
	}
	NetworkStateChangedHandle.Reset();
	CharacterBootstrapHandle.Reset();
	WorldSessionDescriptorHandle.Reset();
	NetworkSubsystem.Reset();

	TArray<TObjectPtr<UMMOClientFeature>> FeaturesToDeactivate = MoveTemp(FeatureObjects);
	{
		TGuardValue<bool> FeatureRegistryGuard(bFeatureRegistryCallbackActive, true);
		for (int32 Index = FeaturesToDeactivate.Num() - 1; Index >= 0; --Index)
		{
			if (UMMOClientFeature* Feature = FeaturesToDeactivate[Index])
			{
				Feature->DeactivateInternal();
			}
		}
	}
	PendingConfiguredFeatureObjects.Reset();
	Features.Reset();
	FeatureRegistrationOrder.Reset();
	Operations.Reset();
	OperationDeadlines.Reset();
	ActiveOperationsByCorrelation.Reset();
	CompletedOperationOrder.Reset();
	bConfiguredFeaturesActivated = false;
	bDisconnectStateInvalidated = false;
	bManualDisconnectInProgress = false;
	bInvalidatingSession = false;
	bHasPendingResetPhaseBroadcast = false;
	PendingResetOldPhase = EMMOClientSessionPhase::Offline;
	bFeatureRegistryCallbackActive = false;
	bSessionCallbackActive = false;
	bHasPendingNetworkStateChange = false;

	bInitialized = false;
	SetTickableTickType(ETickableTickType::Never);
	Super::Deinitialize();
}

void UMMOClientBusinessSubsystem::BeginDestroy()
{
	bInitialized = false;
	SetTickableTickType(ETickableTickType::Never);
	Super::BeginDestroy();
}

void UMMOClientBusinessSubsystem::Tick(float DeltaTime)
{
	(void)DeltaTime;
	if (bHasPendingNetworkStateChange && !bSessionCallbackActive
		&& !bInvalidatingSession)
	{
		const EMMONetworkState OldState = PendingNetworkOldState;
		const EMMONetworkState NewState = PendingNetworkNewState;
		bHasPendingNetworkStateChange = false;
		HandleNetworkStateChanged(OldState, NewState);
	}
	if (!bConfiguredFeaturesActivated)
	{
		bConfiguredFeaturesActivated = true;
		ActivateConfiguredFeatures();
	}
	ExpireOperations(FPlatformTime::Seconds());
}

TStatId UMMOClientBusinessSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMMOClientBusinessSubsystem, STATGROUP_Tickables);
}

bool UMMOClientBusinessSubsystem::IsTickable() const
{
	return bInitialized && !IsTemplate() && !HasAnyFlags(RF_ClassDefaultObject);
}

bool UMMOClientBusinessSubsystem::SetRuntimeMode(
	EMMOClientRuntimeMode Mode, FString& OutError)
{
	OutError.Reset();
	if (bInvalidatingSession || bSessionCallbackActive)
	{
		OutError = bInvalidatingSession
			? TEXT("session_reset_in_progress")
			: TEXT("session_callback_active");
		return false;
	}
	if (Session.Phase != EMMOClientSessionPhase::Offline || Session.AccountId != 0)
	{
		OutError = TEXT("runtime_mode_requires_offline_session");
		return false;
	}
	if (Session.Mode == Mode) return true;
	const EMMOClientRuntimeMode OldMode = Session.Mode;
	Session.Mode = Mode;
	InvalidateSession(EMMOClientFeatureScope::Application,
		EMMOClientResetReason::Manual);
	OnRuntimeModeChanged.Broadcast(OldMode, Mode);
	return true;
}

bool UMMOClientBusinessSubsystem::NotifyAuthenticationStarted(FString& OutError)
{
	OutError.Reset();
	if (bInvalidatingSession || bSessionCallbackActive)
	{
		OutError = bInvalidatingSession
			? TEXT("session_reset_in_progress")
			: TEXT("session_callback_active");
		return false;
	}
	if (Session.Phase == EMMOClientSessionPhase::ShuttingDown
		|| Session.Phase == EMMOClientSessionPhase::InWorld
		|| Session.Phase == EMMOClientSessionPhase::LoadingWorld
		|| Session.Phase == EMMOClientSessionPhase::LeavingWorld)
	{
		OutError = TEXT("authentication_phase_invalid");
		return false;
	}
	TransitionSession(EMMOClientSessionPhase::Authenticating);
	return true;
}

bool UMMOClientBusinessSubsystem::NotifyAccountAuthenticated(
	int64 AccountId, FString& OutError)
{
	OutError.Reset();
	if (bInvalidatingSession || bSessionCallbackActive)
	{
		OutError = bInvalidatingSession
			? TEXT("session_reset_in_progress")
			: TEXT("session_callback_active");
		return false;
	}
	if (AccountId <= 0 || (Session.Phase != EMMOClientSessionPhase::Authenticating
		&& Session.Phase != EMMOClientSessionPhase::CharacterSelect))
	{
		OutError = TEXT("authenticated_account_context_invalid");
		return false;
	}

	if (Session.AccountId != 0 && Session.AccountId != AccountId)
	{
		InvalidateSession(EMMOClientFeatureScope::Account, EMMOClientResetReason::Logout);
	}
	Session.AccountId = AccountId;
	Session.CharacterId = 0;
	Session.EntityId = 0;
	Session.WorldInstanceId = 0;
	bDisconnectStateInvalidated = false;
	bManualDisconnectInProgress = false;
	TransitionSession(EMMOClientSessionPhase::CharacterSelect);
	return true;
}

bool UMMOClientBusinessSubsystem::BeginWorldEntry(
	int64 CharacterId, int64 WorldInstanceId, FString& OutError)
{
	OutError.Reset();
	if (bInvalidatingSession || bSessionCallbackActive)
	{
		OutError = bInvalidatingSession
			? TEXT("session_reset_in_progress")
			: TEXT("session_callback_active");
		return false;
	}
	if (Session.Phase != EMMOClientSessionPhase::CharacterSelect
		|| Session.AccountId <= 0 || CharacterId <= 0 || WorldInstanceId <= 0)
	{
		OutError = TEXT("world_entry_context_invalid");
		return false;
	}

	if (Session.CharacterId != 0 && Session.CharacterId != CharacterId)
	{
		InvalidateSession(EMMOClientFeatureScope::Character,
			EMMOClientResetReason::CharacterChanged);
	}
	Session.CharacterId = CharacterId;
	Session.EntityId = 0;
	Session.WorldInstanceId = WorldInstanceId;
	TransitionSession(EMMOClientSessionPhase::LoadingWorld);
	return true;
}

bool UMMOClientBusinessSubsystem::NotifyWorldReady(int64 EntityId, FString& OutError)
{
	OutError.Reset();
	if (bInvalidatingSession || bSessionCallbackActive)
	{
		OutError = bInvalidatingSession
			? TEXT("session_reset_in_progress")
			: TEXT("session_callback_active");
		return false;
	}
	if (Session.Phase != EMMOClientSessionPhase::LoadingWorld
		|| Session.CharacterId <= 0 || EntityId <= 0)
	{
		OutError = TEXT("world_ready_context_invalid");
		return false;
	}

	if (Session.Mode == EMMOClientRuntimeMode::Online)
	{
		UMMONetworkSubsystem* Network = NetworkSubsystem.Get();
		if (!Network || !Network->SetWorldSessionReady(true))
		{
			OutError = Network ? Network->GetLastError() : TEXT("network_subsystem_unavailable");
			return false;
		}
		if (!Network->PrepareRuntimeV2WorldSession(
			Session.CharacterId, Session.WorldInstanceId))
		{
			OutError = Network->GetLastError();
			Network->SetWorldSessionReady(false);
			return false;
		}
		if (Network->RequestCharacterBootstrap(0) == 0)
		{
			OutError = Network->GetLastError();
			Network->SetWorldSessionReady(false);
			return false;
		}
		if (Session.ServerId <= 0) Session.ServerId = Network->GetServerId();
	}

	Session.EntityId = EntityId;
	TransitionSession(EMMOClientSessionPhase::InWorld);
	return true;
}

void UMMOClientBusinessSubsystem::HandleCharacterBootstrap(
	const mmo::CharacterBootstrapResult& Result)
{
	UMMONetworkSubsystem* Network = NetworkSubsystem.Get();
	if (bInvalidatingSession || bSessionCallbackActive
		|| Session.Mode != EMMOClientRuntimeMode::Online
		|| Session.Phase != EMMOClientSessionPhase::InWorld
		|| !Network || !Network->IsWorldSessionReady())
	{
		return;
	}
	const mmo::CharacterBootstrapSnapshot* Snapshot = Result.snapshot
		? &Result.snapshot.value() : nullptr;
	if (!Result.succeeded() || !Snapshot
		|| Snapshot->account_id.value != static_cast<uint64>(Session.AccountId)
		|| Snapshot->character_id.value
			!= static_cast<uint64>(Session.CharacterId)
		|| Snapshot->entity_id.value != static_cast<uint64>(Session.EntityId))
	{
		UE_LOG(LogMMOClientBusiness, Error,
			TEXT("Authoritative world bootstrap failed or mismatched the active session."));
		return;
	}
	if (Network->GetRuntimeStreamState()
			!= EMMORuntimeStreamState::Unbound
		|| Network->RequestSkillBook() == 0)
	{
		UE_LOG(LogMMOClientBusiness, Error,
			TEXT("Unable to request the skill baseline after world bootstrap."));
	}
}

void UMMOClientBusinessSubsystem::HandleWorldSessionDescriptor(
	const mmo::world_session_wire::WorldSessionDescriptor& Descriptor)
{
	if (bInvalidatingSession || bSessionCallbackActive
		|| Session.Mode != EMMOClientRuntimeMode::Online
		|| !Descriptor.isValid()
		|| Descriptor.account_id.value > static_cast<uint64>(MAX_int64)
		|| Descriptor.character_id.value > static_cast<uint64>(MAX_int64)
		|| Descriptor.entity_id.value > static_cast<uint64>(MAX_int64)
		|| Descriptor.world_instance_id.value > static_cast<uint64>(MAX_int64)
		|| Descriptor.server_id > static_cast<uint32>(MAX_int32))
	{
		UE_LOG(LogMMOClientBusiness, Error,
			TEXT("Rejected an invalid or reentrant MMO world-session descriptor."));
		return;
	}

	const int64 AccountId = static_cast<int64>(Descriptor.account_id.value);
	const int64 CharacterId = static_cast<int64>(Descriptor.character_id.value);
	const int64 EntityId = static_cast<int64>(Descriptor.entity_id.value);
	const int64 WorldInstanceId =
		static_cast<int64>(Descriptor.world_instance_id.value);
	if (Session.AccountId != AccountId)
	{
		UE_LOG(LogMMOClientBusiness, Error,
			TEXT("Rejected an MMO world-session descriptor for another account."));
		return;
	}
	if (Session.Phase == EMMOClientSessionPhase::InWorld)
	{
		if (Session.CharacterId == CharacterId && Session.EntityId == EntityId
			&& Session.WorldInstanceId == WorldInstanceId)
		{
			const UMMONetworkSubsystem* Network = NetworkSubsystem.Get();
			if (!Network || Network->GetRuntimeStreamState()
				!= EMMORuntimeStreamState::BarrierBlocked) return;
			if (Descriptor.issued_at_ms <= LastWorldSessionIssuedAtMs)
			{
				UE_LOG(LogMMOClientBusiness, Error,
					TEXT("Rejected a stale MMO world-session rebuild descriptor."));
				return;
			}
			// Gate only forwards a descriptor for a new internal world-entry
			// generation after the barrier. Re-enter through the normal world
			// boundary so a same public world id cannot retain old projections.
			ResetFeaturesFromScope(
				EMMOClientFeatureScope::World, EMMOClientResetReason::WorldTravel);
		}
		else
		{
			UE_LOG(LogMMOClientBusiness, Error,
				TEXT("Rejected an MMO world-session descriptor that conflicts with the active world."));
			return;
		}
	}

	FString Error;
	if (Session.Phase == EMMOClientSessionPhase::CharacterSelect)
	{
		if (!BeginWorldEntry(CharacterId, WorldInstanceId, Error))
		{
			UE_LOG(LogMMOClientBusiness, Error,
				TEXT("Unable to begin authoritative world entry: %s"), *Error);
			return;
		}
	}
	else if (Session.Phase != EMMOClientSessionPhase::LoadingWorld
		|| Session.CharacterId != CharacterId
		|| Session.WorldInstanceId != WorldInstanceId)
	{
		UE_LOG(LogMMOClientBusiness, Error,
			TEXT("Rejected an MMO world-session descriptor in phase %u."),
			static_cast<uint8>(Session.Phase));
		return;
	}

	Session.ServerId = static_cast<int32>(Descriptor.server_id);
	if (!NotifyWorldReady(EntityId, Error))
	{
		UE_LOG(LogMMOClientBusiness, Error,
			TEXT("Unable to complete authoritative world entry: %s"), *Error);
		return;
	}
	LastWorldSessionIssuedAtMs = Descriptor.issued_at_ms;
}

bool UMMOClientBusinessSubsystem::LeaveWorld(FString& OutError)
{
	OutError.Reset();
	if (bInvalidatingSession || bSessionCallbackActive)
	{
		OutError = bInvalidatingSession
			? TEXT("session_reset_in_progress")
			: TEXT("session_callback_active");
		return false;
	}
	if (Session.Phase != EMMOClientSessionPhase::InWorld
		&& Session.Phase != EMMOClientSessionPhase::LoadingWorld)
	{
		OutError = TEXT("leave_world_phase_invalid");
		return false;
	}

	TransitionSessionForReset(EMMOClientSessionPhase::LeavingWorld);
	if (UMMONetworkSubsystem* Network = NetworkSubsystem.Get())
	{
		Network->SetWorldSessionReady(false);
	}
	InvalidateSession(EMMOClientFeatureScope::Character,
		EMMOClientResetReason::CharacterChanged);
	Session.CharacterId = 0;
	Session.EntityId = 0;
	Session.WorldInstanceId = 0;
	TransitionSession(Session.AccountId > 0
		? EMMOClientSessionPhase::CharacterSelect
		: EMMOClientSessionPhase::Authenticating);
	return true;
}

void UMMOClientBusinessSubsystem::EndSession()
{
	if (bInvalidatingSession || bSessionCallbackActive) return;
	if (bDisconnectStateInvalidated && Session.AccountId == 0
		&& Session.CharacterId == 0 && Session.EntityId == 0)
	{
		return;
	}
	if (UMMONetworkSubsystem* Network = NetworkSubsystem.Get())
	{
		Network->SetWorldSessionReady(false);
	}
	TransitionSessionForReset(NetworkSubsystem.IsValid() && NetworkSubsystem->IsConnected()
		? EMMOClientSessionPhase::Authenticating
		: EMMOClientSessionPhase::Offline);
	InvalidateSession(EMMOClientFeatureScope::Account, EMMOClientResetReason::Logout);
	bDisconnectStateInvalidated = true;
}

bool UMMOClientBusinessSubsystem::HasFeature(FName FeatureId) const
{
	return Features.Contains(FeatureId);
}

bool UMMOClientBusinessSubsystem::GetFeatureState(
	FName FeatureId, FMMOClientFeatureState& OutFeature) const
{
	const FRegisteredFeature* Feature = Features.Find(FeatureId);
	if (!Feature) return false;
	OutFeature = Feature->State;
	return true;
}

TArray<FMMOClientFeatureState> UMMOClientBusinessSubsystem::GetFeatureStates() const
{
	TArray<FMMOClientFeatureState> Result;
	Result.Reserve(FeatureRegistrationOrder.Num());
	for (FName FeatureId : FeatureRegistrationOrder)
	{
		if (const FRegisteredFeature* Feature = Features.Find(FeatureId))
		{
			Result.Add(Feature->State);
		}
	}
	return Result;
}

bool UMMOClientBusinessSubsystem::RegisterNativeFeature(
	FName FeatureId,
	EMMOClientFeatureScope Scope,
	const TArray<FName>& Dependencies,
	const FSimpleDelegate& ResetDelegate,
	FString& OutError,
	EMMOClientFeatureStatus InitialStatus)
{
	OutError.Reset();
	if (bFeatureRegistryCallbackActive)
	{
		OutError = TEXT("feature_registry_callback_active");
		return false;
	}
	if (FeatureId.IsNone() || Features.Contains(FeatureId))
	{
		OutError = TEXT("feature_id_invalid_or_duplicate");
		return false;
	}

	for (FName Dependency : Dependencies)
	{
		const FRegisteredFeature* RegisteredDependency = Features.Find(Dependency);
		if (Dependency.IsNone() || Dependency == FeatureId || !RegisteredDependency
			|| RegisteredDependency->State.Status != EMMOClientFeatureStatus::Ready)
		{
			OutError = FString::Printf(TEXT("feature_dependency_not_ready:%s"), *Dependency.ToString());
			return false;
		}
	}

	FRegisteredFeature Registered;
	Registered.State.FeatureId = FeatureId;
	Registered.State.Scope = Scope;
	Registered.State.Status = InitialStatus;
	Registered.State.Dependencies = Dependencies;
	Registered.ResetDelegate = ResetDelegate;
	Features.Add(FeatureId, Registered);
	FeatureRegistrationOrder.Add(FeatureId);
	bFeatureRegistryCallbackActive = true;
	OnFeatureStateChanged.Broadcast(Registered.State);
	bFeatureRegistryCallbackActive = false;
	return true;
}

bool UMMOClientBusinessSubsystem::RegisterFeatureObject(
	UMMOClientFeature* Feature, FString& OutError)
{
	if (bFeatureRegistryCallbackActive)
	{
		OutError = TEXT("feature_registry_callback_active");
		return false;
	}
	if (!IsValid(Feature))
	{
		OutError = TEXT("feature_object_invalid");
		return false;
	}

	if (!RegisterNativeFeature(Feature->GetFeatureId(), Feature->GetFeatureScope(),
		Feature->GetDependencies(), FSimpleDelegate(), OutError,
		EMMOClientFeatureStatus::Initializing))
	{
		return false;
	}

	FRegisteredFeature& Registered = Features.FindChecked(Feature->GetFeatureId());
	Registered.FeatureObject = Feature;

	bFeatureRegistryCallbackActive = true;
	const bool bActivated = Feature->ActivateInternal(this, OutError);
	bFeatureRegistryCallbackActive = false;
	FRegisteredFeature* RegisteredAfterActivation = Features.Find(Feature->GetFeatureId());
	if (!bActivated || !RegisteredAfterActivation)
	{
		if (RegisteredAfterActivation)
		{
			RegisteredAfterActivation->State.Status = EMMOClientFeatureStatus::Unavailable;
			RegisteredAfterActivation->State.LastErrorReason = FName(*OutError);
			bFeatureRegistryCallbackActive = true;
			const FMMOClientFeatureState FeatureSnapshot = RegisteredAfterActivation->State;
			OnFeatureStateChanged.Broadcast(FeatureSnapshot);
			bFeatureRegistryCallbackActive = false;
		}
		Features.Remove(Feature->GetFeatureId());
		FeatureRegistrationOrder.Remove(Feature->GetFeatureId());
		return false;
	}

	FeatureObjects.Add(Feature);
	RegisteredAfterActivation->State.Status = EMMOClientFeatureStatus::Ready;
	RegisteredAfterActivation->State.LastErrorReason = NAME_None;
	bFeatureRegistryCallbackActive = true;
	const FMMOClientFeatureState FeatureSnapshot = RegisteredAfterActivation->State;
	OnFeatureStateChanged.Broadcast(FeatureSnapshot);
	bFeatureRegistryCallbackActive = false;
	return true;
}

bool UMMOClientBusinessSubsystem::UnregisterFeature(FName FeatureId)
{
	if (bFeatureRegistryCallbackActive) return false;
	FRegisteredFeature* Feature = Features.Find(FeatureId);
	if (!Feature) return false;

	for (const TPair<FName, FRegisteredFeature>& Pair : Features)
	{
		if (Pair.Key != FeatureId && Pair.Value.State.Dependencies.Contains(FeatureId))
		{
			return false;
		}
	}
	bFeatureRegistryCallbackActive = true;
	TArray<int64> FeatureOperations;
	for (const TPair<int64, FMMOClientOperation>& Pair : Operations)
	{
		if (!Pair.Value.IsTerminal() && Pair.Value.FeatureId == FeatureId)
		{
			FeatureOperations.Add(Pair.Key);
		}
	}
	FMMOClientError UnregisteredError;
	UnregisteredError.Category = EMMOClientErrorCategory::Dispatch;
	UnregisteredError.ReasonKey = TEXT("feature_unregistered");
	UnregisteredError.DebugMessage = TEXT("The owning MMO client feature was unregistered.");
	for (int64 OperationId : FeatureOperations)
	{
		FailOperationInternal(OperationId, UnregisteredError);
	}

	if (UMMOClientFeature* Object = Feature->FeatureObject.Get())
	{
		Object->DeactivateInternal();
		FeatureObjects.Remove(Object);
	}
	Features.Remove(FeatureId);
	FeatureRegistrationOrder.Remove(FeatureId);
	bFeatureRegistryCallbackActive = false;
	return true;
}

bool UMMOClientBusinessSubsystem::SetFeatureStatus(
	FName FeatureId, EMMOClientFeatureStatus Status, FName ErrorReason)
{
	if (bFeatureRegistryCallbackActive) return false;
	FRegisteredFeature* Feature = Features.Find(FeatureId);
	if (!Feature) return false;

	if (Status == EMMOClientFeatureStatus::Ready)
	{
		for (FName Dependency : Feature->State.Dependencies)
		{
			const FRegisteredFeature* RegisteredDependency = Features.Find(Dependency);
			if (!RegisteredDependency
				|| RegisteredDependency->State.Status != EMMOClientFeatureStatus::Ready)
			{
				return false;
			}
		}
	}

	if (Feature->State.Status == Status && Feature->State.LastErrorReason == ErrorReason)
	{
		return true;
	}
	Feature->State.Status = Status;
	Feature->State.LastErrorReason = ErrorReason;
	const bool bWasInRegistryCallback = bFeatureRegistryCallbackActive;
	bFeatureRegistryCallbackActive = true;
	const FMMOClientFeatureState FeatureSnapshot = Feature->State;
	OnFeatureStateChanged.Broadcast(FeatureSnapshot);
	bFeatureRegistryCallbackActive = bWasInRegistryCallback;

	TArray<FName> Dependents;
	for (const TPair<FName, FRegisteredFeature>& Pair : Features)
	{
		if (Pair.Value.State.Dependencies.Contains(FeatureId))
		{
			Dependents.Add(Pair.Key);
		}
	}
	for (FName DependentId : Dependents)
	{
		FRegisteredFeature* Dependent = Features.Find(DependentId);
		if (!Dependent) continue;
		if (Status != EMMOClientFeatureStatus::Ready
			&& Dependent->State.Status == EMMOClientFeatureStatus::Ready)
		{
			SetFeatureStatus(DependentId, EMMOClientFeatureStatus::Degraded,
				TEXT("dependency_not_ready"));
		}
		else if (Status == EMMOClientFeatureStatus::Ready
			&& Dependent->State.Status == EMMOClientFeatureStatus::Degraded
			&& Dependent->State.LastErrorReason == TEXT("dependency_not_ready"))
		{
			const bool bAllDependenciesReady = Algo::AllOf(
				Dependent->State.Dependencies, [this](FName DependencyId)
				{
					const FRegisteredFeature* Dependency = Features.Find(DependencyId);
					return Dependency
						&& Dependency->State.Status == EMMOClientFeatureStatus::Ready;
				});
			if (bAllDependenciesReady)
			{
				SetFeatureStatus(DependentId, EMMOClientFeatureStatus::Ready);
			}
		}
	}
	return true;
}

int64 UMMOClientBusinessSubsystem::BeginOperation(
	FName FeatureId,
	FName Action,
	const FString& CorrelationKey,
	float TimeoutSeconds,
	bool bAllowDuplicate,
	FString& OutError)
{
	OutError.Reset();
	if (bInvalidatingSession || bFeatureRegistryCallbackActive
		|| bSessionCallbackActive)
	{
		OutError = bInvalidatingSession
			? TEXT("session_reset_in_progress")
			: (bFeatureRegistryCallbackActive
				? TEXT("feature_registry_callback_active")
				: TEXT("session_callback_active"));
		return 0;
	}
	const FRegisteredFeature* Feature = Features.Find(FeatureId);
	if (!Feature || Feature->State.Status != EMMOClientFeatureStatus::Ready || Action.IsNone())
	{
		OutError = TEXT("operation_feature_or_action_unavailable");
		return 0;
	}
	if (!CanSubmitOperation(*Feature, OutError)) return 0;

	const FString FullCorrelationKey = MakeOperationCorrelationKey(
		FeatureId, Action, CorrelationKey);
	if (!bAllowDuplicate && !FullCorrelationKey.IsEmpty())
	{
		if (const int64* ExistingId = ActiveOperationsByCorrelation.Find(FullCorrelationKey))
		{
			if (const FMMOClientOperation* Existing = Operations.Find(*ExistingId);
				Existing && !Existing->IsTerminal())
			{
				return *ExistingId;
			}
			ActiveOperationsByCorrelation.Remove(FullCorrelationKey);
		}
	}

	const int64 OperationId = AllocateOperationId();
	if (OperationId <= 0)
	{
		OutError = TEXT("operation_id_exhausted");
		return 0;
	}

	const UMMOClientBusinessSettings* Settings = GetDefault<UMMOClientBusinessSettings>();
	const float EffectiveTimeout = TimeoutSeconds > 0.0f
		? TimeoutSeconds
		: Settings->DefaultOperationTimeoutSeconds;
	const int64 NowMs = UtcNowMs();
	FMMOClientOperation Operation;
	Operation.OperationId = OperationId;
	Operation.FeatureId = FeatureId;
	Operation.Action = Action;
	Operation.CorrelationKey = CorrelationKey;
	Operation.Status = EMMOClientOperationStatus::Queued;
	Operation.SessionEpoch = Session.SessionEpoch;
	Operation.CharacterId = Session.CharacterId;
	Operation.CreatedAtMs = NowMs;
	Operation.UpdatedAtMs = NowMs;
	Operations.Add(OperationId, Operation);
	OperationDeadlines.Add(OperationId,
		FPlatformTime::Seconds() + FMath::Max(0.1f, EffectiveTimeout));
	if (!bAllowDuplicate && !FullCorrelationKey.IsEmpty())
	{
		ActiveOperationsByCorrelation.Add(FullCorrelationKey, OperationId);
	}
	OnOperationChanged.Broadcast(Operation);
	return OperationId;
}

bool UMMOClientBusinessSubsystem::MarkOperationDispatching(int64 OperationId)
{
	FMMOClientOperation* Operation = Operations.Find(OperationId);
	if (bInvalidatingSession || bFeatureRegistryCallbackActive
		|| !Operation || Operation->IsTerminal()
		|| Operation->SessionEpoch != Session.SessionEpoch
		|| Operation->Status != EMMOClientOperationStatus::Queued) return false;
	Operation->Status = EMMOClientOperationStatus::Dispatching;
	Operation->UpdatedAtMs = UtcNowMs();
	const FMMOClientOperation Snapshot = *Operation;
	OnOperationChanged.Broadcast(Snapshot);
	return true;
}

bool UMMOClientBusinessSubsystem::MarkOperationAwaitingServer(int64 OperationId)
{
	FMMOClientOperation* Operation = Operations.Find(OperationId);
	if (bInvalidatingSession || bFeatureRegistryCallbackActive
		|| !Operation || Operation->IsTerminal()
		|| Operation->SessionEpoch != Session.SessionEpoch
		|| (Operation->Status != EMMOClientOperationStatus::Queued
			&& Operation->Status != EMMOClientOperationStatus::Dispatching)) return false;
	Operation->Status = EMMOClientOperationStatus::AwaitingServer;
	Operation->UpdatedAtMs = UtcNowMs();
	const FMMOClientOperation Snapshot = *Operation;
	OnOperationChanged.Broadcast(Snapshot);
	return true;
}

bool UMMOClientBusinessSubsystem::CompleteOperation(
	int64 OperationId, int64 AuthoritativeRevision)
{
	FMMOClientOperation* Operation = Operations.Find(OperationId);
	if (bInvalidatingSession || bFeatureRegistryCallbackActive
		|| !Operation || Operation->IsTerminal()
		|| Operation->SessionEpoch != Session.SessionEpoch) return false;
	Operation->Status = EMMOClientOperationStatus::Succeeded;
	Operation->AuthoritativeRevision = FMath::Max<int64>(0, AuthoritativeRevision);
	Operation->Error = {};
	FinalizeOperation(*Operation);
	return true;
}

bool UMMOClientBusinessSubsystem::FailOperation(
	int64 OperationId, const FMMOClientError& Error)
{
	const FMMOClientOperation* Operation = Operations.Find(OperationId);
	if (bInvalidatingSession || bFeatureRegistryCallbackActive
		|| !Operation || Operation->IsTerminal()
		|| Operation->SessionEpoch != Session.SessionEpoch) return false;
	return FailOperationInternal(OperationId, Error);
}

bool UMMOClientBusinessSubsystem::FailOperationInternal(
	int64 OperationId, const FMMOClientError& Error)
{
	FMMOClientOperation* Operation = Operations.Find(OperationId);
	if (!Operation || Operation->IsTerminal()) return false;
	Operation->Error = Error;
	if (!Operation->Error.IsSet())
	{
		Operation->Error.Category = EMMOClientErrorCategory::Internal;
		Operation->Error.ReasonKey = TEXT("operation_failed");
	}
	Operation->Status = Operation->Error.Category == EMMOClientErrorCategory::Timeout
		? EMMOClientOperationStatus::TimedOut
		: (Operation->Error.Category == EMMOClientErrorCategory::Cancelled
			? EMMOClientOperationStatus::Cancelled
			: EMMOClientOperationStatus::Failed);
	FinalizeOperation(*Operation);
	return true;
}

bool UMMOClientBusinessSubsystem::CancelOperation(int64 OperationId, FName ReasonKey)
{
	FMMOClientError Error;
	Error.Category = EMMOClientErrorCategory::Cancelled;
	Error.ReasonKey = ReasonKey.IsNone() ? FName(TEXT("operation_cancelled")) : ReasonKey;
	Error.DebugMessage = TEXT("The client operation was cancelled.");
	return FailOperation(OperationId, Error);
}

bool UMMOClientBusinessSubsystem::GetOperation(
	int64 OperationId, FMMOClientOperation& OutOperation) const
{
	const FMMOClientOperation* Operation = Operations.Find(OperationId);
	if (!Operation) return false;
	OutOperation = *Operation;
	return true;
}

TArray<FMMOClientOperation> UMMOClientBusinessSubsystem::GetActiveOperations(
	FName FeatureId) const
{
	TArray<FMMOClientOperation> Result;
	for (const TPair<int64, FMMOClientOperation>& Pair : Operations)
	{
		if (!Pair.Value.IsTerminal()
			&& (FeatureId.IsNone() || Pair.Value.FeatureId == FeatureId))
		{
			Result.Add(Pair.Value);
		}
	}
	Result.Sort([](const FMMOClientOperation& Left, const FMMOClientOperation& Right)
	{
		return Left.OperationId < Right.OperationId;
	});
	return Result;
}

TArray<FMMOClientOperation> UMMOClientBusinessSubsystem::GetRecentOperations(
	int32 MaximumEntries) const
{
	TArray<FMMOClientOperation> Result;
	const int32 ClampedMaximum = FMath::Max(0, MaximumEntries);
	for (int32 Index = CompletedOperationOrder.Num() - 1;
		Index >= 0 && Result.Num() < ClampedMaximum; --Index)
	{
		if (const FMMOClientOperation* Operation = Operations.Find(CompletedOperationOrder[Index]))
		{
			Result.Add(*Operation);
		}
	}
	return Result;
}

void UMMOClientBusinessSubsystem::ResetFeaturesFromScope(
	EMMOClientFeatureScope Scope, EMMOClientResetReason Reason)
{
	if (bInvalidatingSession || bSessionCallbackActive) return;
	if (UMMONetworkSubsystem* Network = NetworkSubsystem.Get())
	{
		Network->SetWorldSessionReady(false);
	}

	EMMOClientSessionPhase TargetPhase = EMMOClientSessionPhase::Offline;
	if (Reason == EMMOClientResetReason::Shutdown)
	{
		TargetPhase = EMMOClientSessionPhase::ShuttingDown;
	}
	else if (Reason == EMMOClientResetReason::ConnectionLost)
	{
		TargetPhase = EMMOClientSessionPhase::Reconnecting;
	}
	else if (static_cast<uint8>(Scope)
		>= static_cast<uint8>(EMMOClientFeatureScope::Character)
		&& Session.AccountId > 0)
	{
		// World/character projection resets return to a coherent selection
		// boundary. The caller can then BeginWorldEntry again.
		TargetPhase = EMMOClientSessionPhase::CharacterSelect;
	}
	else if (NetworkSubsystem.IsValid() && NetworkSubsystem->IsConnected())
	{
		TargetPhase = EMMOClientSessionPhase::Authenticating;
	}
	TransitionSessionForReset(TargetPhase);
	InvalidateSession(Scope, Reason);
}

void UMMOClientBusinessSubsystem::InitializeBuiltInFeatures(
	FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UMMOClientStateSubsystem>();
	Collection.InitializeDependency<UMMOCharacterGameplayStateSubsystem>();
	Collection.InitializeDependency<UMMOCombatStateSubsystem>();
	Collection.InitializeDependency<UMMOWorldInteractionStateSubsystem>();
	Collection.InitializeDependency<UMMOClientMovementStateSubsystem>();
	Collection.InitializeDependency<UMMOClientSocialStateSubsystem>();
	Collection.InitializeDependency<UMMOClientCommunityStateSubsystem>();
	Collection.InitializeDependency<UMMOClientEconomyStateSubsystem>();
	Collection.InitializeDependency<UMMOClientTargetingSubsystem>();

	UGameInstance* GameInstance = GetGameInstance();
	if (!GameInstance) return;
	FString Error;
	UMMOClientStateSubsystem* Character = GameInstance->GetSubsystem<UMMOClientStateSubsystem>();
	UMMOCharacterGameplayStateSubsystem* Gameplay =
		GameInstance->GetSubsystem<UMMOCharacterGameplayStateSubsystem>();
	UMMOWorldInteractionStateSubsystem* World =
		GameInstance->GetSubsystem<UMMOWorldInteractionStateSubsystem>();
	UMMOCombatStateSubsystem* Combat = GameInstance->GetSubsystem<UMMOCombatStateSubsystem>();
	UMMOClientMovementStateSubsystem* Movement =
		GameInstance->GetSubsystem<UMMOClientMovementStateSubsystem>();
	UMMOClientSocialStateSubsystem* Social =
		GameInstance->GetSubsystem<UMMOClientSocialStateSubsystem>();
	UMMOClientCommunityStateSubsystem* Community =
		GameInstance->GetSubsystem<UMMOClientCommunityStateSubsystem>();
	UMMOClientEconomyStateSubsystem* Economy =
		GameInstance->GetSubsystem<UMMOClientEconomyStateSubsystem>();
	UMMOClientTargetingSubsystem* Targeting =
		GameInstance->GetSubsystem<UMMOClientTargetingSubsystem>();

	RegisterNativeFeature(FMMOClientFeatureIds::Character,
		EMMOClientFeatureScope::Character, {},
		Character ? FSimpleDelegate::CreateUObject(
			Character, &UMMOClientStateSubsystem::ClearAuthoritativeState) : FSimpleDelegate(), Error);
	RegisterNativeFeature(FMMOClientFeatureIds::Inventory,
		EMMOClientFeatureScope::Character, {FMMOClientFeatureIds::Character}, {}, Error);
	RegisterNativeFeature(FMMOClientFeatureIds::Gameplay,
		EMMOClientFeatureScope::Character, {FMMOClientFeatureIds::Character},
		Gameplay ? FSimpleDelegate::CreateUObject(
			Gameplay, &UMMOCharacterGameplayStateSubsystem::ClearAuthoritativeGameplayState) : FSimpleDelegate(), Error);
	RegisterNativeFeature(FMMOClientFeatureIds::World,
		EMMOClientFeatureScope::World, {FMMOClientFeatureIds::Character},
		World ? FSimpleDelegate::CreateUObject(
			World, &UMMOWorldInteractionStateSubsystem::ClearAuthoritativeWorldInteractionState) : FSimpleDelegate(), Error);
	RegisterNativeFeature(FMMOClientFeatureIds::Combat,
		EMMOClientFeatureScope::World, {FMMOClientFeatureIds::Character},
		Combat ? FSimpleDelegate::CreateUObject(
			Combat, &UMMOCombatStateSubsystem::ClearAuthoritativeCombatState) : FSimpleDelegate(), Error);
	RegisterNativeFeature(FMMOClientFeatureIds::Movement,
		EMMOClientFeatureScope::World, {FMMOClientFeatureIds::World},
		Movement ? FSimpleDelegate::CreateUObject(
			Movement, &UMMOClientMovementStateSubsystem::ClearAuthoritativeMovementState) : FSimpleDelegate(), Error);
	RegisterNativeFeature(FMMOClientFeatureIds::Social,
		EMMOClientFeatureScope::Character, {FMMOClientFeatureIds::Character},
		Social ? FSimpleDelegate::CreateUObject(
			Social, &UMMOClientSocialStateSubsystem::ClearAuthoritativeSocialState) : FSimpleDelegate(), Error);
	RegisterNativeFeature(FMMOClientFeatureIds::Community,
		EMMOClientFeatureScope::Character, {FMMOClientFeatureIds::Character},
		Community ? FSimpleDelegate::CreateUObject(
			Community, &UMMOClientCommunityStateSubsystem::ClearAuthoritativeCommunityState) : FSimpleDelegate(), Error);
	RegisterNativeFeature(FMMOClientFeatureIds::Economy,
		EMMOClientFeatureScope::Character, {FMMOClientFeatureIds::Character},
		Economy ? FSimpleDelegate::CreateUObject(
			Economy, &UMMOClientEconomyStateSubsystem::ClearAuthoritativeEconomyState) : FSimpleDelegate(), Error);
	RegisterNativeFeature(FMMOClientFeatureIds::Targeting,
		EMMOClientFeatureScope::World,
		{FMMOClientFeatureIds::World, FMMOClientFeatureIds::Combat},
		Targeting ? FSimpleDelegate::CreateUObject(
			Targeting, &UMMOClientTargetingSubsystem::ClearCurrentTarget) : FSimpleDelegate(), Error);

	if (!Error.IsEmpty())
	{
		UE_LOG(LogMMOClientBusiness, Error,
			TEXT("Built-in MMO client feature registration failed: %s"), *Error);
	}
}

void UMMOClientBusinessSubsystem::InitializeConfiguredFeatures()
{
	for (const TSoftClassPtr<UMMOClientFeature>& SoftClass
		: GetDefault<UMMOClientBusinessSettings>()->FeatureClasses)
	{
		UClass* FeatureClass = SoftClass.LoadSynchronous();
		if (!FeatureClass || FeatureClass->HasAnyClassFlags(CLASS_Abstract))
		{
			UE_LOG(LogMMOClientBusiness, Error,
				TEXT("Configured MMO client feature class is missing or abstract: %s"),
				*SoftClass.ToString());
			continue;
		}
		PendingConfiguredFeatureObjects.Add(
			NewObject<UMMOClientFeature>(this, FeatureClass));
	}
}

void UMMOClientBusinessSubsystem::ActivateConfiguredFeatures()
{
	while (!PendingConfiguredFeatureObjects.IsEmpty())
	{
		bool bMadeProgress = false;
		for (int32 Index = PendingConfiguredFeatureObjects.Num() - 1;
			Index >= 0; --Index)
		{
			UMMOClientFeature* Feature = PendingConfiguredFeatureObjects[Index];
			const bool bDependenciesPresent = Algo::AllOf(
				Feature->GetDependencies(), [this](FName Dependency)
				{
					const FRegisteredFeature* Registered = Features.Find(Dependency);
					return Registered
						&& Registered->State.Status == EMMOClientFeatureStatus::Ready;
				});
			if (!bDependenciesPresent) continue;

			FString Error;
			if (!RegisterFeatureObject(Feature, Error))
			{
				UE_LOG(LogMMOClientBusiness, Error,
					TEXT("MMO client feature %s failed to activate: %s"),
					*Feature->GetFeatureId().ToString(), *Error);
			}
			PendingConfiguredFeatureObjects.RemoveAtSwap(Index);
			bMadeProgress = true;
		}

		if (!bMadeProgress)
		{
			for (UMMOClientFeature* Feature : PendingConfiguredFeatureObjects)
			{
				UE_LOG(LogMMOClientBusiness, Error,
					TEXT("MMO client feature %s has missing or cyclic dependencies."),
					Feature ? *Feature->GetFeatureId().ToString() : TEXT("<null>"));
			}
			PendingConfiguredFeatureObjects.Reset();
			break;
		}
	}
}

void UMMOClientBusinessSubsystem::HandleNetworkStateChanged(
	EMMONetworkState OldState, EMMONetworkState NewState)
{
	if (bSessionCallbackActive || bInvalidatingSession)
	{
		PendingNetworkOldState = OldState;
		PendingNetworkNewState = NewState;
		bHasPendingNetworkStateChange = true;
		return;
	}
	if (Session.Mode != EMMOClientRuntimeMode::Online) return;

	switch (NewState)
	{
	case EMMONetworkState::Resolving:
	case EMMONetworkState::Connecting:
	{
		bManualDisconnectInProgress = false;
		Session.ServerId = 0;
		const bool bWasWorldBound = Session.Phase == EMMOClientSessionPhase::InWorld
			|| Session.Phase == EMMOClientSessionPhase::LoadingWorld
			|| Session.Phase == EMMOClientSessionPhase::LeavingWorld;
		if (Session.Phase != EMMOClientSessionPhase::Reconnecting)
		{
			if (bWasWorldBound)
			{
				TransitionSessionForReset(EMMOClientSessionPhase::Connecting);
			}
			else
			{
				TransitionSession(EMMOClientSessionPhase::Connecting);
			}
		}
		// Connected -> Resolving is an explicit endpoint handoff (normally Login
		// -> Gate), not a transport failure. Preserve the authenticated account;
		// only abandon an already-bound character/world.
		if ((OldState == EMMONetworkState::Connected
			|| OldState == EMMONetworkState::Handshaking) && bWasWorldBound)
		{
			InvalidateSession(EMMOClientFeatureScope::Character,
				EMMOClientResetReason::CharacterChanged);
		}
		BroadcastSessionContextIfChanged();
		break;
	}

	case EMMONetworkState::Handshaking:
		TransitionSession(EMMOClientSessionPhase::Authenticating);
		break;

	case EMMONetworkState::Connected:
		bDisconnectStateInvalidated = false;
		bManualDisconnectInProgress = false;
		Session.ServerId = NetworkSubsystem.IsValid() ? NetworkSubsystem->GetServerId() : 0;
		TransitionSession(EMMOClientSessionPhase::Authenticating);
		break;

	case EMMONetworkState::Backoff:
		if (!bDisconnectStateInvalidated)
		{
			TransitionSessionForReset(EMMOClientSessionPhase::Reconnecting);
			InvalidateSession(EMMOClientFeatureScope::Account,
				EMMOClientResetReason::ConnectionLost);
			bDisconnectStateInvalidated = true;
		}
		else
		{
			TransitionSession(EMMOClientSessionPhase::Reconnecting);
		}
		break;

	case EMMONetworkState::Closing:
		bManualDisconnectInProgress = true;
		if (!bDisconnectStateInvalidated)
		{
			TransitionSessionForReset(EMMOClientSessionPhase::LeavingWorld);
			InvalidateSession(EMMOClientFeatureScope::Account,
				EMMOClientResetReason::Manual);
			bDisconnectStateInvalidated = true;
		}
		else
		{
			TransitionSession(EMMOClientSessionPhase::LeavingWorld);
		}
		break;

	case EMMONetworkState::Disconnected:
		if (!bDisconnectStateInvalidated)
		{
			TransitionSessionForReset(EMMOClientSessionPhase::Offline);
			InvalidateSession(EMMOClientFeatureScope::Account,
				bManualDisconnectInProgress
					? EMMOClientResetReason::Manual
					: EMMOClientResetReason::ConnectionLost);
			bDisconnectStateInvalidated = true;
		}
		else
		{
			TransitionSession(EMMOClientSessionPhase::Offline);
		}
		break;
	}
}

void UMMOClientBusinessSubsystem::TransitionSession(EMMOClientSessionPhase NewPhase)
{
	if (Session.Phase == NewPhase)
	{
		BroadcastSessionContextIfChanged();
		return;
	}
	const EMMOClientSessionPhase OldPhase = Session.Phase;
	Session.Phase = NewPhase;
	const FMMOClientSessionContext SessionSnapshot = Session;
	{
		TGuardValue<bool> SessionCallbackGuard(bSessionCallbackActive, true);
		BroadcastSessionContextIfChanged();
		OnSessionPhaseChanged.Broadcast(OldPhase, SessionSnapshot);
	}
}

void UMMOClientBusinessSubsystem::TransitionSessionForReset(
	EMMOClientSessionPhase NewPhase)
{
	if (Session.Phase == NewPhase) return;
	if (!bHasPendingResetPhaseBroadcast)
	{
		PendingResetOldPhase = Session.Phase;
		bHasPendingResetPhaseBroadcast = true;
	}
	Session.Phase = NewPhase;
}

void UMMOClientBusinessSubsystem::BroadcastSessionContextIfChanged()
{
	if (Session == LastBroadcastSessionContext) return;
	const FMMOClientSessionContext OldContext = LastBroadcastSessionContext;
	const FMMOClientSessionContext NewContext = Session;
	// Commit the snapshot before invoking observers so nested reads and any
	// permitted re-entrant transition compare against the state being emitted.
	LastBroadcastSessionContext = NewContext;
	TGuardValue<bool> SessionCallbackGuard(bSessionCallbackActive, true);
	OnSessionContextChanged.Broadcast(OldContext, NewContext);
}

void UMMOClientBusinessSubsystem::InvalidateSession(
	EMMOClientFeatureScope Scope, EMMOClientResetReason Reason)
{
	if (bInvalidatingSession || bSessionCallbackActive) return;
	bInvalidatingSession = true;
	const bool bWasInRegistryCallback = bFeatureRegistryCallbackActive;
	bFeatureRegistryCallbackActive = true;
	Session.SessionEpoch = Session.SessionEpoch >= MAX_int64
		? 1
		: Session.SessionEpoch + 1;

	// Clear invalid identities before any failure/reset delegate broadcasts.
	// Re-entrant observers therefore never see a new epoch paired with an old
	// character or world.
	if (static_cast<uint8>(Scope) <= static_cast<uint8>(EMMOClientFeatureScope::Account))
	{
		Session.AccountId = 0;
		Session.ServerId = 0;
		LastWorldSessionIssuedAtMs = 0;
	}
	if (static_cast<uint8>(Scope) <= static_cast<uint8>(EMMOClientFeatureScope::Character))
	{
		Session.CharacterId = 0;
		Session.EntityId = 0;
		Session.WorldInstanceId = 0;
	}
	else if (Scope == EMMOClientFeatureScope::World)
	{
		Session.EntityId = 0;
		Session.WorldInstanceId = 0;
	}
	{
		TGuardValue<bool> SessionCallbackGuard(bSessionCallbackActive, true);
		BroadcastSessionContextIfChanged();
		if (bHasPendingResetPhaseBroadcast)
		{
			const EMMOClientSessionPhase OldPhase = PendingResetOldPhase;
			bHasPendingResetPhaseBroadcast = false;
			PendingResetOldPhase = Session.Phase;
			const FMMOClientSessionContext SessionSnapshot = Session;
			OnSessionPhaseChanged.Broadcast(OldPhase, SessionSnapshot);
		}
	}

	const FName FailureReason = Reason == EMMOClientResetReason::ConnectionLost
		? FName(TEXT("connection_lost"))
		: (Reason == EMMOClientResetReason::Logout
			? FName(TEXT("logged_out"))
			: FName(TEXT("session_reset")));
	// SessionEpoch is global, so every active operation becomes stale whenever
	// it advances, even when only World projections are reset.
	FailActiveOperationsForScope(EMMOClientFeatureScope::Application,
		FailureReason,
		Reason == EMMOClientResetReason::ConnectionLost);

	for (int32 Index = FeatureRegistrationOrder.Num() - 1; Index >= 0; --Index)
	{
		FRegisteredFeature* Feature = Features.Find(FeatureRegistrationOrder[Index]);
		if (!Feature || static_cast<uint8>(Feature->State.Scope) < static_cast<uint8>(Scope))
		{
			continue;
		}
		if (UMMOClientFeature* FeatureObject = Feature->FeatureObject.Get())
		{
			FeatureObject->ResetInternal(Reason);
		}
		if (Feature->ResetDelegate.IsBound())
		{
			Feature->ResetDelegate.Execute();
		}
	}

	// Defensive second sweep protects against code that bypasses the command
	// gateway and attempts to create work from a reset callback.
	FailActiveOperationsForScope(EMMOClientFeatureScope::Application, FailureReason,
		Reason == EMMOClientResetReason::ConnectionLost);
	OnRuntimeReset.Broadcast(Reason, Session.SessionEpoch);
	bFeatureRegistryCallbackActive = bWasInRegistryCallback;
	bInvalidatingSession = false;
}

void UMMOClientBusinessSubsystem::FailActiveOperationsForScope(
	EMMOClientFeatureScope Scope, FName ReasonKey, bool bRetryable)
{
	TArray<int64> ToFail;
	for (const TPair<int64, FMMOClientOperation>& Pair : Operations)
	{
		const FRegisteredFeature* Feature = Features.Find(Pair.Value.FeatureId);
		if (!Pair.Value.IsTerminal() && Feature
			&& static_cast<uint8>(Feature->State.Scope) >= static_cast<uint8>(Scope))
		{
			ToFail.Add(Pair.Key);
		}
	}

	const FMMOClientError Error =
		MMOClientBusinessPrivate::MakeSessionError(ReasonKey, bRetryable);
	for (int64 OperationId : ToFail)
	{
		FailOperationInternal(OperationId, Error);
	}
}

void UMMOClientBusinessSubsystem::ExpireOperations(double CurrentTimeSeconds)
{
	TArray<int64> Expired;
	for (const TPair<int64, double>& Pair : OperationDeadlines)
	{
		if (CurrentTimeSeconds >= Pair.Value) Expired.Add(Pair.Key);
	}

	for (int64 OperationId : Expired)
	{
		FMMOClientError Error;
		Error.Category = EMMOClientErrorCategory::Timeout;
		Error.ReasonKey = TEXT("operation_timeout");
		Error.DebugMessage = TEXT("The MMO client operation exceeded its deadline.");
		Error.bRetryable = true;
		FailOperationInternal(OperationId, Error);
	}
}

void UMMOClientBusinessSubsystem::FinalizeOperation(FMMOClientOperation& Operation)
{
	Operation.UpdatedAtMs = UtcNowMs();
	OperationDeadlines.Remove(Operation.OperationId);
	const FString FullCorrelationKey = MakeOperationCorrelationKey(
		Operation.FeatureId, Operation.Action, Operation.CorrelationKey);
	if (!FullCorrelationKey.IsEmpty())
	{
		const int64* MappedOperationId =
			ActiveOperationsByCorrelation.Find(FullCorrelationKey);
		if (MappedOperationId && *MappedOperationId == Operation.OperationId)
		{
			ActiveOperationsByCorrelation.Remove(FullCorrelationKey);
		}
	}
	CompletedOperationOrder.Add(Operation.OperationId);
	const FMMOClientOperation Snapshot = Operation;
	OnOperationChanged.Broadcast(Snapshot);
	TrimOperationHistory();
}

void UMMOClientBusinessSubsystem::TrimOperationHistory()
{
	const int32 MaximumHistory = FMath::Max(
		16, GetDefault<UMMOClientBusinessSettings>()->MaximumOperationHistory);
	while (CompletedOperationOrder.Num() > MaximumHistory)
	{
		const int64 OldestId = CompletedOperationOrder[0];
		CompletedOperationOrder.RemoveAt(0);
		Operations.Remove(OldestId);
	}
}

bool UMMOClientBusinessSubsystem::CanSubmitOperation(
	const FRegisteredFeature& Feature, FString& OutError) const
{
	const bool bCharacterBound = Session.AccountId > 0 && Session.CharacterId > 0;
	switch (Feature.State.Scope)
	{
	case EMMOClientFeatureScope::Application:
		if (Session.Phase != EMMOClientSessionPhase::ShuttingDown) return true;
		break;

	case EMMOClientFeatureScope::Account:
		if (Session.AccountId > 0
			&& (Session.Phase == EMMOClientSessionPhase::CharacterSelect
				|| Session.Phase == EMMOClientSessionPhase::LoadingWorld
				|| Session.Phase == EMMOClientSessionPhase::InWorld)) return true;
		break;

	case EMMOClientFeatureScope::Character:
		if (bCharacterBound
			&& (Session.Phase == EMMOClientSessionPhase::LoadingWorld
				|| Session.Phase == EMMOClientSessionPhase::InWorld)) return true;
		break;

	case EMMOClientFeatureScope::World:
		if (bCharacterBound && Session.EntityId > 0
			&& Session.Phase == EMMOClientSessionPhase::InWorld) return true;
		break;
	}

	OutError = TEXT("feature_session_scope_not_ready");
	return false;
}

FString UMMOClientBusinessSubsystem::MakeOperationCorrelationKey(
	FName FeatureId, FName Action, const FString& CorrelationKey) const
{
	if (CorrelationKey.IsEmpty()) return {};
	return FString::Printf(TEXT("%s|%s|%s"),
		*FeatureId.ToString(), *Action.ToString(), *CorrelationKey);
}

int64 UMMOClientBusinessSubsystem::AllocateOperationId()
{
	if (NextOperationId <= 0 || NextOperationId == MAX_int64)
	{
		NextOperationId = 1;
	}
	for (int32 Attempt = 0; Attempt < 1024; ++Attempt)
	{
		const int64 Candidate = NextOperationId++;
		if (!Operations.Contains(Candidate)) return Candidate;
	}
	return 0;
}

int64 UMMOClientBusinessSubsystem::UtcNowMs()
{
	const FDateTime Now = FDateTime::UtcNow();
	return Now.ToUnixTimestamp() * 1000 + Now.GetMillisecond();
}
