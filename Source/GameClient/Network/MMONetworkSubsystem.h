#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Domain/CharacterBootstrapTypes.h"
#include "MMO/Domain/SkillWireProtocol.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "MMONetworkSubsystem.generated.h"

class FInternetAddr;
class FSocket;
struct FAddressInfoResult;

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

DECLARE_MULTICAST_DELEGATE_TwoParams(FMMONetworkStateChanged, EMMONetworkState, EMMONetworkState);
DECLARE_MULTICAST_DELEGATE_TwoParams(FMMONetworkFrameReceived, uint16, const TArray<uint8>&);
DECLARE_MULTICAST_DELEGATE_OneParam(FMMONetworkFailure, const FString&);
DECLARE_MULTICAST_DELEGATE_OneParam(FMMOCharacterBootstrapReceived, const mmo::CharacterBootstrapResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(FMMOEquipItemResultReceived, const mmo::EquipItemResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMOSkillCastResultReceived, const mmo::skill_wire::SkillCastWireResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMOSkillBookResultReceived, const mmo::skill_wire::SkillBookWireResult&);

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
	FString GetLastError() const { return LastError; }

	UFUNCTION(BlueprintPure, Category = "MMO|Network")
	int32 GetServerId() const { return static_cast<int32>(ServerId); }

	FMMONetworkStateChanged OnStateChanged;
	FMMONetworkFrameReceived OnFrameReceived;
	FMMONetworkFailure OnConnectionFailure;
	FMMOCharacterBootstrapReceived OnCharacterBootstrapReceived;
	FMMOEquipItemResultReceived OnEquipItemResultReceived;
	FMMOSkillCastResultReceived OnSkillCastResultReceived;
	FMMOSkillBookResultReceived OnSkillBookResultReceived;

private:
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
	bool bInitialized = false;
	bool bManualDisconnect = false;
	bool bHandshakeSmokeTest = false;
	bool bPendingAutoConnect = false;
	bool bWorldSessionReady = false;
	bool bResettingTransport = false;
};
