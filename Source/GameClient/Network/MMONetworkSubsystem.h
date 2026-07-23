#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Domain/CharacterBootstrapTypes.h"
#include "MMO/Domain/SkillEventWireProtocol.h"
#include "MMO/Domain/SkillEventWireProtocolV2.h"
#include "MMO/Domain/SkillWireProtocol.h"
#include "MMO/Domain/WorldSessionWireProtocol.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "MMONetworkSubsystem.generated.h"

class FInternetAddr;
class FSocket;
class UMMOCombatStateSubsystem;
struct FAddressInfoResult;
struct FMMOClientRuntimeRecoveryApplied;

UENUM(BlueprintType)
enum class EMMONetworkState : uint8
{
	Disconnected,
	Resolving,
	Connecting,
	Handshaking,
	Connected,
	Backoff,
	Closing
};

UENUM(BlueprintType)
enum class EMMORuntimeStreamState : uint8
{
	Unbound,
	Binding,
	Available,
	Recovering,
	BarrierBlocked,
	Unavailable
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FMMONetworkStateChanged, EMMONetworkState, EMMONetworkState);
DECLARE_MULTICAST_DELEGATE_TwoParams(
	FMMORuntimeStreamStateChanged,
	EMMORuntimeStreamState,
	EMMORuntimeStreamState);
DECLARE_MULTICAST_DELEGATE_TwoParams(FMMONetworkFrameReceived, uint16, const TArray<uint8>&);
DECLARE_MULTICAST_DELEGATE_OneParam(FMMONetworkFailure, const FString&);
DECLARE_MULTICAST_DELEGATE_OneParam(FMMOCharacterBootstrapReceived, const mmo::CharacterBootstrapResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMOWorldSessionDescriptorReceived,
	const mmo::world_session_wire::WorldSessionDescriptor&);
DECLARE_MULTICAST_DELEGATE_OneParam(FMMOEquipItemResultReceived, const mmo::EquipItemResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMOSkillCastResultReceived, const mmo::skill_wire::SkillCastWireResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMOSkillBookResultReceived, const mmo::skill_wire::SkillBookWireResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMOSkillBookSnapshotApplied, const mmo::skill_wire::SkillBookWireResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMOSkillBookMutationResultReceived,
	const mmo::skill_wire::SkillBookMutationWireResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMORuntimeRecoverySkillEnergyReceived, int32);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMORuntimeRecoveryAppliedReceived,
	const FMMOClientRuntimeRecoveryApplied&);

UCLASS()
class GAMECLIENT_API UMMONetworkSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	UMMONetworkSubsystem();
	virtual void BeginDestroy() override;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	bool ConnectLoginServer();

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	bool ConnectGateServer();

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	bool ConnectToServer(const FString& Host, int32 Port);

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	void Disconnect();

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	bool SendCommand(int32 Command, const TArray<uint8>& Payload);

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	int64 RequestCharacterBootstrap(int64 KnownSnapshotRevision = 0);

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	int64 RequestEquipItem(int64 ItemInstanceId, int32 EquipmentSlot);

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	int64 RequestSkillCast(int64 SkillId, const FMMOClientTargetSpec& Target);

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	int64 RequestSkillBook();

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	int64 RequestLearnSkill(int64 SkillId);

	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	int64 RequestUpgradeSkill(int64 SkillId);

	// Set true only after the legacy Gate login and role-load flow succeeds.
	UFUNCTION(BlueprintCallable, Category = "MMO|Network")
	bool SetWorldSessionReady(bool bReady);

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	bool IsWorldSessionReady() const { return bWorldSessionReady; }

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	EMMONetworkState GetConnectionState() const { return ConnectionState; }

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	bool IsConnected() const { return ConnectionState == EMMONetworkState::Connected; }

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	bool IsRuntimeEventRecoveryDegraded() const
	{
		return bRuntimeSchemaBlocked || bRuntimeEventRecoveryDegraded
			|| RuntimeStreamState == EMMORuntimeStreamState::BarrierBlocked
			|| RuntimeStreamState == EMMORuntimeStreamState::Unavailable;
	}

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	EMMORuntimeStreamState GetRuntimeStreamState() const
	{
		return RuntimeStreamState;
	}

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	bool IsRuntimeStreamAvailable() const
	{
		return RuntimeStreamState == EMMORuntimeStreamState::Available;
	}

	bool PrepareRuntimeV2WorldSession(int64 CharacterId, int64 WorldInstanceId);

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	FString GetLastError() const { return LastError; }

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	int32 GetServerId() const { return static_cast<int32>(ServerId); }

	FMMONetworkStateChanged OnStateChanged;
	FMMORuntimeStreamStateChanged OnRuntimeStreamStateChanged;
	FMMONetworkFrameReceived OnFrameReceived;
	FMMONetworkFailure OnConnectionFailure;
	FMMOCharacterBootstrapReceived OnCharacterBootstrapReceived;
	FMMOWorldSessionDescriptorReceived OnWorldSessionDescriptorReceived;
	FMMOEquipItemResultReceived OnEquipItemResultReceived;
	FMMOSkillCastResultReceived OnSkillCastResultReceived;
	FMMOSkillBookResultReceived OnSkillBookResultReceived;
	FMMOSkillBookSnapshotApplied OnSkillBookSnapshotApplied;
	FMMOSkillBookMutationResultReceived OnSkillBookMutationResultReceived;
	FMMORuntimeRecoverySkillEnergyReceived OnRuntimeRecoverySkillEnergyReceived;
	FMMORuntimeRecoveryAppliedReceived OnRuntimeRecoveryApplied;

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FMMONetworkRuntimeRecoveryPolicyTest;
	friend class FMMONetworkRuntimeSchemaDispatchTest;
	friend class FMMONetworkRuntimeV2BindingTest;
	friend class FMMONetworkRuntimeV2FragmentTest;
	friend class FMMONetworkRuntimeV2BarrierTest;
	friend class FMMOClientBusinessWorldDescriptorTest;
#endif
	enum class EEndpointRole : uint8
	{
		Custom,
		Login,
		Gate
	};

	struct FPendingDomainRequest
	{
		uint16 Command = 0;
		double DeadlineSeconds = 0.0;
	};

	struct FPendingSkillCast
	{
		mmo::SkillCastCommand Command;
		mmo::CastId CastId;
		mmo::SkillCastPhase LastPhase = mmo::SkillCastPhase::Uninitialized;
	};

	struct FPendingSkillBookMutation
	{
		mmo::skill_wire::SkillBookMutationWireRequest Request;
		mmo::TimestampMs CurrentLearnedAtMs{};
	};

	bool ConnectEndpoint(const FString& Host, int32 Port, EEndpointRole Role);
	void BeginResolve();
	void TickResolve();
	void HandleResolveComplete(uint32 Generation, FAddressInfoResult&& Result);
	void BeginSocketConnect(const FInternetAddr& Address);
	void TickConnect();
	void TickConnected(double CurrentTimeSeconds);
	void PumpReceive(double CurrentTimeSeconds);
	void PumpSend();
	void ProcessBufferedFrames(double CurrentTimeSeconds);
	void HandleFrame(uint16 Command, const TArray<uint8>& Payload, double CurrentTimeSeconds);
	bool QueueFrame(uint16 Command, TConstArrayView<uint8> Payload);
	bool QueueDomainRequest(uint16 Command, mmo::RequestId RequestId, TConstArrayView<uint8> IntentPayload);
	int64 RequestSkillBookInternal();
	int64 RequestSkillBookMutation(
		mmo::skill_wire::SkillBookMutationOperation Operation,
		int64 SkillId);
	void RequestSkillBookResyncAfterMutation(
		double CurrentTimeSeconds,
		uint64 MutationRequestId,
		uint64 RequiredSkillBookRevision = 0);
	bool ScheduleSkillBookRetry(double CurrentTimeSeconds);
	void TickSkillBookRetry(double CurrentTimeSeconds);
	void ResetSkillBookRetry();
	void ResetSkillBookMutationResync();
	bool RequestRuntimeEventRecovery(double CurrentTimeSeconds);
	bool RequestRuntimeEventRecovery(
		double CurrentTimeSeconds, UMMOCombatStateSubsystem* State);
	bool ScheduleRuntimeEventRecoveryRetry(double CurrentTimeSeconds);
	void TickRuntimeEventRecovery(double CurrentTimeSeconds);
	void ResetRuntimeEventRecovery();
	void ResetRuntimeSchemaBinding();
	bool TryBindRuntimeV2FromSkillBook(
		const mmo::skill_wire::SkillBookWireResult& Result,
		double CurrentTimeSeconds);
	bool QueueRuntimeV2RecoveryRequest(
		mmo::skill_event_wire::v2::RecoveryOperation Operation,
		uint64 BarrierId,
		double CurrentTimeSeconds);
	bool BeginRuntimeV2GapRecovery(double CurrentTimeSeconds, const TCHAR* ReasonKey);
	void HandleRuntimeV2EventFrame(
		const TArray<uint8>& Payload,
		double CurrentTimeSeconds);
	void HandleRuntimeV2RecoveryFrame(
		const TArray<uint8>& Payload,
		double CurrentTimeSeconds);
	void TickRuntimeV2Stream(double CurrentTimeSeconds);
	void ResetRuntimeV2Stream();
	void TransitionRuntimeStream(EMMORuntimeStreamState NewState);
	bool RuntimeV2IdentityMatches(
		const mmo::skill_event_wire::v2::RuntimeIdentity& Identity) const;
	bool TakePendingDomainRequest(uint16 Command, mmo::RequestId RequestId);
	void ExpireDomainRequests(double CurrentTimeSeconds);
	void FailPendingDomainRequests(const char* ReasonKey);
	mmo::RequestId AllocateRequestId();
	bool QueueSecurityRequest();
	void QueueHeartbeat(double CurrentTimeSeconds);
	void TransitionTo(EMMONetworkState NewState);
	void FailConnection(const FString& Reason, bool bAllowReconnect = true);
	void ScheduleReconnect();
	void ResetTransport();
	void DestroySocket();
	FString ResolveServerHost() const;
	int32 ResolveServerPort(const TCHAR* EnvironmentVariable, int32 ConfiguredPort) const;
	FString ResolveLegacySafeCode() const;
	bool IsWouldBlockError(int32 ErrorCode) const;
	void FinishHandshakeSmokeTest(bool bSucceeded);

	UPROPERTY(VisibleAnywhere, Category = "MMO|Network")
	EMMONetworkState ConnectionState = EMMONetworkState::Disconnected;

	FSocket* Socket = nullptr;
	TSharedPtr<FInternetAddr> RemoteAddress;
	FString DesiredHost;
	int32 DesiredPort = 0;
	EEndpointRole DesiredRole = EEndpointRole::Custom;
	TArray<uint8> ReceiveBuffer;
	TArray<TArray<uint8>> SendQueue;
	int32 SendQueueOffset = 0;
	uint8 ActiveRCode = 130;
	uint32 ServerId = 0;
	FString LastError;
	double StateEnteredAtSeconds = 0.0;
	double LastReceiveAtSeconds = 0.0;
	double LastHeartbeatSentAtSeconds = 0.0;
	double ReconnectAtSeconds = 0.0;
	int32 ReconnectAttempt = 0;
	uint32 ResolveGeneration = 0;
	uint64 NextRequestId = 1;
	TMap<uint64, FPendingDomainRequest> PendingDomainRequests;
	TMap<uint64, FPendingSkillCast> PendingSkillCasts;
	TMap<uint64, FPendingSkillBookMutation> PendingSkillBookMutations;
	double SkillBookRetryAtSeconds = 0.0;
	double SkillBookRetryWindowEndsAtSeconds = 0.0;
	int32 SkillBookRetryCount = 0;
	bool bSkillBookRetryScheduled = false;
	bool bSkillBookResyncRequired = false;
	uint64 SkillBookResyncRequestIdFloor = 0;
	uint64 RequiredSkillBookRevisionAfterMutation = 0;
	double RuntimeEventRecoveryRetryAtSeconds = 0.0;
	int32 RuntimeEventRecoveryAttemptCount = 0;
	bool bRuntimeEventRecoveryRequired = false;
	bool bRuntimeEventRecoveryRetryScheduled = false;
	bool bRuntimeEventRecoveryDegraded = false;
	bool bRuntimeSchemaBlocked = false;
	EMMORuntimeStreamState RuntimeStreamState = EMMORuntimeStreamState::Unbound;
	int64 RuntimeV2CharacterId = 0;
	int64 RuntimeV2WorldInstanceId = 0;
	mmo::skill_event_wire::v2::RuntimeIdentity RuntimeV2Identity{};
	mmo::skill_event_wire::v2::RecoveryRequest PendingRuntimeV2Request{};
	std::vector<mmo::skill_event_wire::v2::RuntimeEventBatch>
		PendingRuntimeV2Fragments;
	double PendingRuntimeV2RequestDeadlineSeconds = 0.0;
	double PendingRuntimeV2FragmentDeadlineSeconds = 0.0;
	uint64 RuntimeV2BarrierId = 0;
	uint64 RuntimeV2SkillBookRequestFloor = 0;
	bool bHasPendingRuntimeV2Request = false;
	bool bRuntimeV2AwaitingSkillBook = false;
	bool bInitialized = false;
	bool bManualDisconnect = false;
	bool bHandshakeSmokeTest = false;
	bool bPendingAutoConnect = false;
	bool bWorldSessionReady = false;
	bool bResettingTransport = false;
};
