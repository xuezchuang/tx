#include "Network/MMONetworkSubsystem.h"

#include "Network/LegacyWireCodec.h"
#include "Network/MMOClientSettings.h"
#include "Config/ConfigManager.h"
#include "MMO/Domain/MmoWireProtocol.h"
#include "MMO/MMOCharacterGameplayStateSubsystem.h"
#include "MMO/MMOClientStateSubsystem.h"

#include "AddressInfoTypes.h"
#include "Async/Async.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "IPAddress.h"
#include "Misc/CommandLine.h"
#include "Misc/DateTime.h"
#include "Misc/Parse.h"
#include "Misc/SecureHash.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

DEFINE_LOG_CATEGORY_STATIC(LogMMONetwork, Log, All);

namespace
{
	constexpr uint16 CommandHeartbeat = 60000;
	constexpr uint16 CommandRCode = 65001;
	constexpr uint16 CommandSecurity = 65002;
	constexpr uint16 CommandCharacterBootstrap = 10000;
	constexpr uint16 CommandEquipItem = 10010;
	constexpr uint16 CommandSkillCast = mmo::skill_wire::CommandSkillCast;
	constexpr uint16 CommandSkillBook = mmo::skill_wire::CommandSkillBook;
	constexpr int32 SecurityHashBytes = 35;
	constexpr int32 MaximumQueuedFrames = 1024;

	void AppendUInt32LittleEndian(TArray<uint8>& Buffer, uint32 Value)
	{
		Buffer.Add(static_cast<uint8>(Value & 0xffu));
		Buffer.Add(static_cast<uint8>((Value >> 8u) & 0xffu));
		Buffer.Add(static_cast<uint8>((Value >> 16u) & 0xffu));
		Buffer.Add(static_cast<uint8>((Value >> 24u) & 0xffu));
	}

	void AppendUInt64LittleEndian(TArray<uint8>& Buffer, uint64 Value)
	{
		for (uint32 Shift = 0; Shift < 64; Shift += 8)
		{
			Buffer.Add(static_cast<uint8>((Value >> Shift) & 0xffu));
		}
	}

	uint16 ReadUInt16LittleEndian(TConstArrayView<uint8> Buffer, int32 Offset)
	{
		return static_cast<uint16>(Buffer[Offset])
			| (static_cast<uint16>(Buffer[Offset + 1]) << 8u);
	}

	uint32 ReadUInt32LittleEndian(TConstArrayView<uint8> Buffer, int32 Offset)
	{
		return static_cast<uint32>(Buffer[Offset])
			| (static_cast<uint32>(Buffer[Offset + 1]) << 8u)
			| (static_cast<uint32>(Buffer[Offset + 2]) << 16u)
			| (static_cast<uint32>(Buffer[Offset + 3]) << 24u);
	}

	uint64 GetUnixTimeMilliseconds()
	{
		const FDateTime Now = FDateTime::UtcNow();
		return static_cast<uint64>(Now.ToUnixTimestamp()) * 1000u
			+ static_cast<uint64>(Now.GetMillisecond());
	}

	bool BuildDomainTarget(const FMMOClientTargetSpec& Source, mmo::TargetSpec& OutTarget)
	{
		const uint8 Kind = static_cast<uint8>(Source.Kind);
		const uint8 EntityKind = static_cast<uint8>(Source.Entity.Kind);
		if (Kind > static_cast<uint8>(mmo::TargetKind::Direction)
			|| EntityKind > static_cast<uint8>(mmo::EntityKind::Projectile)
			|| Source.Location.ContainsNaN() || Source.Direction.ContainsNaN())
		{
			return false;
		}
		OutTarget = mmo::TargetSpec{};
		OutTarget.kind = static_cast<mmo::TargetKind>(Kind);
		if (Source.Entity.EntityId > 0)
		{
			OutTarget.entity.id = mmo::EntityId{static_cast<uint64>(Source.Entity.EntityId)};
			OutTarget.entity.kind = static_cast<mmo::EntityKind>(EntityKind);
		}
		OutTarget.position_centimeters = {Source.Location.X, Source.Location.Y, Source.Location.Z};
		const FVector Direction = Source.Direction.GetSafeNormal();
		OutTarget.direction = {Direction.X, Direction.Y, Direction.Z};
		return OutTarget.kind != mmo::TargetKind::Entity
			|| (OutTarget.entity.id.isValid() && OutTarget.entity.kind != mmo::EntityKind::Unknown);
	}

	bool IsTerminalSkillPhase(const mmo::SkillCastPhase Phase)
	{
		return Phase == mmo::SkillCastPhase::Completed
			|| Phase == mmo::SkillCastPhase::Interrupted
			|| Phase == mmo::SkillCastPhase::Cancelled
			|| Phase == mmo::SkillCastPhase::Rejected;
	}

	bool IsValidSkillPhaseTransition(
		const mmo::SkillCastPhase Previous, const mmo::SkillCastPhase Next)
	{
		if (Previous == mmo::SkillCastPhase::Uninitialized)
		{
			return Next >= mmo::SkillCastPhase::Requested
				&& Next <= mmo::SkillCastPhase::Rejected;
		}
		if (IsTerminalSkillPhase(Previous) || Next == mmo::SkillCastPhase::Rejected)
		{
			return false;
		}
		switch (Previous)
		{
		case mmo::SkillCastPhase::Requested:
			return Next == mmo::SkillCastPhase::Casting
				|| Next == mmo::SkillCastPhase::Channeling
				|| IsTerminalSkillPhase(Next);
		case mmo::SkillCastPhase::Casting:
			return Next == mmo::SkillCastPhase::Channeling
				|| Next == mmo::SkillCastPhase::Completed
				|| Next == mmo::SkillCastPhase::Interrupted
				|| Next == mmo::SkillCastPhase::Cancelled;
		case mmo::SkillCastPhase::Channeling:
			return Next == mmo::SkillCastPhase::Completed
				|| Next == mmo::SkillCastPhase::Interrupted
				|| Next == mmo::SkillCastPhase::Cancelled;
		default:
			return false;
		}
	}
}

UMMONetworkSubsystem::UMMONetworkSubsystem()
	: FTickableGameObject(ETickableTickType::Never)
{
}

void UMMONetworkSubsystem::BeginDestroy()
{
	bInitialized = false;
	bPendingAutoConnect = false;
	++ResolveGeneration;
	DestroySocket();
	SetTickableTickType(ETickableTickType::Never);
	Super::BeginDestroy();
}

void UMMONetworkSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bInitialized = true;
	StateEnteredAtSeconds = FPlatformTime::Seconds();
	bHandshakeSmokeTest = FParse::Param(FCommandLine::Get(), TEXT("MMOHandshakeSmokeTest"));
	bPendingAutoConnect = bHandshakeSmokeTest || FParse::Param(FCommandLine::Get(), TEXT("MMOAutoConnectLogin"));
	SetTickableTickType(ETickableTickType::Conditional);
}

void UMMONetworkSubsystem::Deinitialize()
{
	bInitialized = false;
	bPendingAutoConnect = false;
	SetTickableTickType(ETickableTickType::Never);
	bManualDisconnect = true;
	ResetTransport();
	ConnectionState = EMMONetworkState::Disconnected;
	Super::Deinitialize();
}

void UMMONetworkSubsystem::Tick(float DeltaTime)
{
	(void)DeltaTime;
	if (bPendingAutoConnect)
	{
		bPendingAutoConnect = false;
		ConnectLoginServer();
		return;
	}

	const double CurrentTimeSeconds = FPlatformTime::Seconds();

	switch (ConnectionState)
	{
	case EMMONetworkState::Resolving:
		TickResolve();
		break;

	case EMMONetworkState::Connecting:
		TickConnect();
		break;

	case EMMONetworkState::Handshaking:
	case EMMONetworkState::Connected:
		TickConnected(CurrentTimeSeconds);
		break;

	case EMMONetworkState::Backoff:
		if (CurrentTimeSeconds >= ReconnectAtSeconds)
		{
			ResetTransport();
			BeginResolve();
		}
		break;

	default:
		break;
	}
}

TStatId UMMONetworkSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMMONetworkSubsystem, STATGROUP_Tickables);
}

bool UMMONetworkSubsystem::IsTickable() const
{
	return bInitialized && !IsTemplate() && !HasAnyFlags(RF_ClassDefaultObject);
}

bool UMMONetworkSubsystem::ConnectLoginServer()
{
	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	int32 Port = ResolveServerPort(TEXT("MMO_LOGIN_PORT"), Settings->LoginPort);
	FParse::Value(FCommandLine::Get(), TEXT("MMOLoginPort="), Port);
	return ConnectEndpoint(ResolveServerHost(), Port, EEndpointRole::Login);
}

bool UMMONetworkSubsystem::ConnectGateServer()
{
	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	int32 Port = ResolveServerPort(TEXT("MMO_GATE_PORT"), Settings->GatePort);
	FParse::Value(FCommandLine::Get(), TEXT("MMOGatePort="), Port);
	return ConnectEndpoint(ResolveServerHost(), Port, EEndpointRole::Gate);
}

bool UMMONetworkSubsystem::ConnectToServer(const FString& Host, int32 Port)
{
	return ConnectEndpoint(Host, Port, EEndpointRole::Custom);
}

bool UMMONetworkSubsystem::ConnectEndpoint(const FString& Host, int32 Port, EEndpointRole Role)
{
	if (bResettingTransport)
	{
		LastError = TEXT("Cannot start a new MMO connection while the previous transport is resetting.");
		return false;
	}
	if (Host.IsEmpty() || Port <= 0 || Port > 65535)
	{
		LastError = TEXT("Invalid MMO server host or port.");
		return false;
	}

	bManualDisconnect = false;
	ReconnectAttempt = 0;
	DesiredHost = Host;
	DesiredPort = Port;
	DesiredRole = Role;
	LastError.Reset();
	ResetTransport();
	BeginResolve();
	return ConnectionState == EMMONetworkState::Resolving;
}

void UMMONetworkSubsystem::Disconnect()
{
	bManualDisconnect = true;
	TransitionTo(EMMONetworkState::Closing);
	ResetTransport();
	TransitionTo(EMMONetworkState::Disconnected);
}

bool UMMONetworkSubsystem::SendCommand(int32 Command, const TArray<uint8>& Payload)
{
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| Command < 0 || Command > MAX_uint16)
	{
		return false;
	}

	return QueueFrame(static_cast<uint16>(Command), Payload);
}

int64 UMMONetworkSubsystem::RequestCharacterBootstrap(int64 KnownSnapshotRevision)
{
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate
		|| !bWorldSessionReady || KnownSnapshotRevision != 0)
	{
		LastError = TEXT("Character bootstrap requires a ready Gate world session and no cached revision.");
		return 0;
	}

	const mmo::RequestId RequestId = AllocateRequestId();
	const mmo::CharacterBootstrapRequest Request{
		mmo::CharacterBootstrapSchemaVersion,
		static_cast<uint64>(KnownSnapshotRevision)};
	std::vector<std::uint8_t> Encoded;
	if (!mmo::wire::EncodeCharacterBootstrapRequest(Request, Encoded))
	{
		return 0;
	}
	const TConstArrayView<uint8> Intent(
		reinterpret_cast<const uint8*>(Encoded.data()),
		static_cast<int32>(Encoded.size()));
	return QueueDomainRequest(CommandCharacterBootstrap, RequestId, Intent)
		? static_cast<int64>(RequestId.value)
		: 0;
}

int64 UMMONetworkSubsystem::RequestEquipItem(int64 ItemInstanceId, int32 EquipmentSlot)
{
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate
		|| !bWorldSessionReady || ItemInstanceId <= 0
		|| EquipmentSlot <= static_cast<int32>(mmo::EquipmentSlot::None)
		|| EquipmentSlot > static_cast<int32>(mmo::EquipmentSlot::Ranged))
	{
		LastError = TEXT("Equip item requires a ready Gate world session and valid item/slot values.");
		return 0;
	}

	const mmo::RequestId RequestId = AllocateRequestId();
	const mmo::EquipItemCommand Request{
		mmo::ItemInstanceId{static_cast<uint64>(ItemInstanceId)},
		static_cast<mmo::EquipmentSlot>(EquipmentSlot)};
	std::vector<std::uint8_t> Encoded;
	if (!mmo::wire::EncodeEquipItemRequest(Request, Encoded))
	{
		return 0;
	}
	const TConstArrayView<uint8> Intent(
		reinterpret_cast<const uint8*>(Encoded.data()),
		static_cast<int32>(Encoded.size()));
	return QueueDomainRequest(CommandEquipItem, RequestId, Intent)
		? static_cast<int64>(RequestId.value)
		: 0;
}

int64 UMMONetworkSubsystem::RequestSkillCast(
	const int64 SkillId, const FMMOClientTargetSpec& Target)
{
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate || !bWorldSessionReady
		|| SkillId <= 0 || SkillId > MAX_uint32)
	{
		LastError = TEXT("Skill cast requires a ready Gate world session and a valid numeric skill id.");
		return 0;
	}

	mmo::SkillCastCommand Command;
	Command.skill_id = mmo::SkillId{static_cast<uint32>(SkillId)};
	if (!BuildDomainTarget(Target, Command.target))
	{
		LastError = TEXT("Skill cast target is invalid.");
		return 0;
	}
	for (const TPair<uint64, FPendingDomainRequest>& Pending : PendingDomainRequests)
	{
		if (Pending.Value.Command == CommandSkillCast)
		{
			LastError = TEXT("A skill cast request is already pending.");
			return 0;
		}
	}

	const mmo::RequestId RequestId = AllocateRequestId();
	std::vector<std::uint8_t> Encoded;
	if (!mmo::skill_wire::EncodeSkillCastRequest(RequestId, Command, Encoded)
		|| !QueueFrame(CommandSkillCast,
			TConstArrayView<uint8>(reinterpret_cast<const uint8*>(Encoded.data()),
				static_cast<int32>(Encoded.size()))))
	{
		LastError = TEXT("Unable to encode or queue the skill cast request.");
		return 0;
	}
	PendingDomainRequests.Add(RequestId.value,
		FPendingDomainRequest{CommandSkillCast,
			FPlatformTime::Seconds() + GetDefault<UMMOClientSettings>()->DomainRequestTimeoutSeconds});
	PendingSkillCasts.Add(RequestId.value, FPendingSkillCast{Command});
	LastError.Reset();
	return static_cast<int64>(RequestId.value);
}

int64 UMMONetworkSubsystem::RequestSkillBook()
{
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate || !bWorldSessionReady)
	{
		LastError = TEXT("Skill book requires a ready Gate world session.");
		return 0;
	}
	for (const TPair<uint64, FPendingDomainRequest>& Pending : PendingDomainRequests)
	{
		if (Pending.Value.Command == CommandSkillBook)
		{
			LastError = TEXT("A skill book request is already pending.");
			return 0;
		}
	}
	const UConfigManager* Config = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const uint64 CatalogFingerprint = Config
		? Config->GetYijianSkillCatalogFingerprint() : 0;
	if (CatalogFingerprint == 0)
	{
		LastError = TEXT("The Yijian skill catalog is unavailable.");
		return 0;
	}

	const mmo::RequestId RequestId = AllocateRequestId();
	std::vector<std::uint8_t> Encoded;
	if (!mmo::skill_wire::EncodeSkillBookRequest(
			RequestId, CatalogFingerprint, Encoded)
		|| !QueueFrame(CommandSkillBook,
			TConstArrayView<uint8>(reinterpret_cast<const uint8*>(Encoded.data()),
				static_cast<int32>(Encoded.size()))))
	{
		LastError = TEXT("Unable to encode or queue the skill book request.");
		return 0;
	}
	PendingDomainRequests.Add(RequestId.value,
		FPendingDomainRequest{CommandSkillBook,
			FPlatformTime::Seconds()
				+ GetDefault<UMMOClientSettings>()->DomainRequestTimeoutSeconds});
	LastError.Reset();
	return static_cast<int64>(RequestId.value);
}

bool UMMONetworkSubsystem::SetWorldSessionReady(bool bReady)
{
	if (bReady && (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate))
	{
		LastError = TEXT("A world session can only become ready on a connected Gate endpoint.");
		return false;
	}
	bWorldSessionReady = bReady;
	if (!bReady)
	{
		FailPendingDomainRequests("world_session_not_ready");
	}
	return true;
}

void UMMONetworkSubsystem::BeginResolve()
{
	ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SocketSubsystem)
	{
		FailConnection(TEXT("Socket subsystem is unavailable."), false);
		return;
	}

	TransitionTo(EMMONetworkState::Resolving);
	StateEnteredAtSeconds = FPlatformTime::Seconds();
	const uint32 Generation = ++ResolveGeneration;
	const TWeakObjectPtr<UMMONetworkSubsystem> WeakThis(this);
	SocketSubsystem->GetAddressInfoAsync(
		[WeakThis, Generation](FAddressInfoResult Result) mutable
		{
			AsyncTask(ENamedThreads::GameThread, [WeakThis, Generation, Result = MoveTemp(Result)]() mutable
			{
				if (UMMONetworkSubsystem* Subsystem = WeakThis.Get())
				{
					Subsystem->HandleResolveComplete(Generation, MoveTemp(Result));
				}
			});
		},
		*DesiredHost,
		nullptr,
		EAddressInfoFlags::Default,
		NAME_None,
		SOCKTYPE_Streaming);
}

void UMMONetworkSubsystem::TickResolve()
{
	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	if (FPlatformTime::Seconds() - StateEnteredAtSeconds > Settings->ConnectTimeoutSeconds)
	{
		FailConnection(TEXT("MMO server DNS resolution timed out."));
		return;
	}

}

void UMMONetworkSubsystem::HandleResolveComplete(uint32 Generation, FAddressInfoResult&& Result)
{
	if (Generation != ResolveGeneration || ConnectionState != EMMONetworkState::Resolving)
	{
		return;
	}

	if (Result.ReturnCode != SE_NO_ERROR || Result.Results.IsEmpty())
	{
		FailConnection(FString::Printf(TEXT("Unable to resolve MMO server %s (error %d)."), *DesiredHost, static_cast<int32>(Result.ReturnCode)));
		return;
	}

	RemoteAddress = Result.Results[0].Address->Clone();
	RemoteAddress->SetPort(DesiredPort);
	BeginSocketConnect(*RemoteAddress);
}

void UMMONetworkSubsystem::BeginSocketConnect(const FInternetAddr& Address)
{
	ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SocketSubsystem)
	{
		FailConnection(TEXT("Socket subsystem is unavailable."), false);
		return;
	}

	DestroySocket();
	Socket = SocketSubsystem->CreateSocket(NAME_Stream, TEXT("MMO TCP Client"), Address.GetProtocolType());
	if (!Socket)
	{
		FailConnection(TEXT("Unable to create MMO TCP socket."));
		return;
	}

	Socket->SetNonBlocking(true);
	Socket->SetNoDelay(true);
	Socket->SetRecvErr(true);

	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	int32 ActualBufferSize = 0;
	Socket->SetReceiveBufferSize(FMath::Max(Settings->MaxFrameBytes * 2, Settings->ReceiveChunkBytes), ActualBufferSize);
	Socket->SetSendBufferSize(FMath::Max(Settings->MaxFrameBytes * 2, Settings->ReceiveChunkBytes), ActualBufferSize);

	const bool bConnectedImmediately = Socket->Connect(Address);
	const int32 ErrorCode = static_cast<int32>(SocketSubsystem->GetLastErrorCode());
	if (!bConnectedImmediately && !IsWouldBlockError(ErrorCode) && Socket->GetConnectionState() != SCS_Connected)
	{
		FailConnection(FString::Printf(TEXT("Unable to connect to %s:%d (socket error %d)."), *DesiredHost, DesiredPort, ErrorCode));
		return;
	}

	TransitionTo(EMMONetworkState::Connecting);
	if (bConnectedImmediately || Socket->GetConnectionState() == SCS_Connected)
	{
		LastReceiveAtSeconds = FPlatformTime::Seconds();
		TransitionTo(EMMONetworkState::Handshaking);
	}
}

void UMMONetworkSubsystem::TickConnect()
{
	if (!Socket)
	{
		FailConnection(TEXT("MMO TCP socket disappeared during connect."));
		return;
	}

	const ESocketConnectionState SocketState = Socket->GetConnectionState();
	if (SocketState == SCS_Connected)
	{
		LastReceiveAtSeconds = FPlatformTime::Seconds();
		TransitionTo(EMMONetworkState::Handshaking);
		return;
	}

	if (SocketState == SCS_ConnectionError)
	{
		FailConnection(FString::Printf(TEXT("Connection to %s:%d failed."), *DesiredHost, DesiredPort));
		return;
	}

	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	if (FPlatformTime::Seconds() - StateEnteredAtSeconds > Settings->ConnectTimeoutSeconds)
	{
		FailConnection(FString::Printf(TEXT("Connection to %s:%d timed out."), *DesiredHost, DesiredPort));
	}
}

void UMMONetworkSubsystem::TickConnected(double CurrentTimeSeconds)
{
	if (!Socket || Socket->GetConnectionState() == SCS_ConnectionError)
	{
		FailConnection(TEXT("MMO TCP connection was lost."));
		return;
	}

	PumpReceive(CurrentTimeSeconds);
	if (ConnectionState != EMMONetworkState::Handshaking && ConnectionState != EMMONetworkState::Connected)
	{
		return;
	}

	PumpSend();
	if (ConnectionState != EMMONetworkState::Handshaking && ConnectionState != EMMONetworkState::Connected)
	{
		return;
	}

	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	if (ConnectionState == EMMONetworkState::Handshaking)
	{
		if (CurrentTimeSeconds - StateEnteredAtSeconds > Settings->ConnectTimeoutSeconds)
		{
			FailConnection(TEXT("MMO security handshake timed out."));
		}
		return;
	}

	ExpireDomainRequests(CurrentTimeSeconds);

	if (CurrentTimeSeconds - LastHeartbeatSentAtSeconds >= Settings->HeartbeatIntervalSeconds)
	{
		QueueHeartbeat(CurrentTimeSeconds);
		PumpSend();
	}

	if (CurrentTimeSeconds - LastReceiveAtSeconds > Settings->HeartbeatTimeoutSeconds)
	{
		FailConnection(TEXT("MMO server heartbeat timed out."));
	}
}

void UMMONetworkSubsystem::PumpReceive(double CurrentTimeSeconds)
{
	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	uint32 PendingBytes = 0;
	while (Socket && Socket->HasPendingData(PendingBytes))
	{
		const int32 ReadCapacity = FMath::Clamp(
			static_cast<int32>(FMath::Min<uint32>(PendingBytes, static_cast<uint32>(MAX_int32))),
			1,
			Settings->ReceiveChunkBytes);

		TArray<uint8> Scratch;
		Scratch.SetNumUninitialized(ReadCapacity);
		int32 BytesRead = 0;
		const bool bReceived = Socket->Recv(Scratch.GetData(), Scratch.Num(), BytesRead, ESocketReceiveFlags::None);
		if (!bReceived)
		{
			ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
			const int32 ErrorCode = SocketSubsystem ? static_cast<int32>(SocketSubsystem->GetLastErrorCode()) : -1;
			if (IsWouldBlockError(ErrorCode))
			{
				break;
			}

			FailConnection(FString::Printf(TEXT("MMO TCP receive failed (socket error %d)."), ErrorCode));
			return;
		}

		if (BytesRead <= 0)
		{
			FailConnection(TEXT("MMO server closed the TCP connection."));
			return;
		}

		ReceiveBuffer.Append(Scratch.GetData(), BytesRead);
		LastReceiveAtSeconds = CurrentTimeSeconds;
		ProcessBufferedFrames(CurrentTimeSeconds);
		if (ConnectionState != EMMONetworkState::Handshaking && ConnectionState != EMMONetworkState::Connected)
		{
			return;
		}
	}

	ProcessBufferedFrames(CurrentTimeSeconds);
}

void UMMONetworkSubsystem::PumpSend()
{
	while (Socket && !SendQueue.IsEmpty())
	{
		TArray<uint8>& Frame = SendQueue[0];
		const int32 RemainingBytes = Frame.Num() - SendQueueOffset;
		if (RemainingBytes <= 0)
		{
			SendQueue.RemoveAt(0);
			SendQueueOffset = 0;
			continue;
		}

		int32 BytesSent = 0;
		const bool bSent = Socket->Send(Frame.GetData() + SendQueueOffset, RemainingBytes, BytesSent);
		if (BytesSent > 0)
		{
			SendQueueOffset += BytesSent;
			continue;
		}

		if (!bSent)
		{
			ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
			const int32 ErrorCode = SocketSubsystem ? static_cast<int32>(SocketSubsystem->GetLastErrorCode()) : -1;
			if (IsWouldBlockError(ErrorCode))
			{
				return;
			}

			FailConnection(FString::Printf(TEXT("MMO TCP send failed (socket error %d)."), ErrorCode));
			return;
		}

		return;
	}
}

void UMMONetworkSubsystem::ProcessBufferedFrames(double CurrentTimeSeconds)
{
	using namespace GameProtocol::LegacyWire;
	const uint32 MaxFrameSize = static_cast<uint32>(FMath::Max(GetDefault<UMMOClientSettings>()->MaxFrameBytes, HeaderSize));

	while (!ReceiveBuffer.IsEmpty())
	{
		FDecodedFrame Frame;
		const EDecodeResult Result = TryDecode(ReceiveBuffer, Frame, ActiveRCode, MaxFrameSize);
		switch (Result)
		{
		case EDecodeResult::NeedMore:
			return;

		case EDecodeResult::InvalidMagic:
			FailConnection(TEXT("MMO server sent an invalid frame magic value."));
			return;

		case EDecodeResult::InvalidLength:
			FailConnection(TEXT("MMO server sent an invalid or oversized frame length."));
			return;

		case EDecodeResult::FrameReady:
			HandleFrame(Frame.Command, Frame.Payload, CurrentTimeSeconds);
			if (ConnectionState != EMMONetworkState::Handshaking && ConnectionState != EMMONetworkState::Connected)
			{
				return;
			}
			break;
		}
	}
}

void UMMONetworkSubsystem::HandleFrame(uint16 Command, const TArray<uint8>& Payload, double CurrentTimeSeconds)
{
	LastReceiveAtSeconds = CurrentTimeSeconds;

	if (ConnectionState == EMMONetworkState::Handshaking)
	{
		if (Command == CommandRCode)
		{
			if (Payload.Num() != 1 || Payload[0] == 0)
			{
				FailConnection(TEXT("MMO server returned an invalid runtime rCode."), false);
				return;
			}

			ActiveRCode = Payload[0];
			if (!QueueSecurityRequest())
			{
				const FString FailureReason = LastError.IsEmpty()
					? TEXT("Unable to build the MMO security handshake request.")
					: LastError;
				FailConnection(FailureReason, false);
			}
			return;
		}

		if (Command == CommandSecurity)
		{
			if (Payload.Num() < 6)
			{
				FailConnection(TEXT("MMO security response is truncated."), false);
				return;
			}

			const uint16 ResultCode = ReadUInt16LittleEndian(Payload, 0);
			if (ResultCode != 0)
			{
				FailConnection(FString::Printf(TEXT("MMO security handshake was rejected (code %u)."), ResultCode), false);
				return;
			}

			ServerId = ReadUInt32LittleEndian(Payload, 2);
			ReconnectAttempt = 0;
			LastHeartbeatSentAtSeconds = CurrentTimeSeconds;
			TransitionTo(EMMONetworkState::Connected);
			UE_LOG(LogMMONetwork, Display, TEXT("MMO TCP handshake succeeded with %s:%d (server id %u)."), *DesiredHost, DesiredPort, ServerId);
			FinishHandshakeSmokeTest(true);
			return;
		}

		FailConnection(FString::Printf(TEXT("Unexpected command %u during MMO security handshake."), Command), false);
		return;
	}

	if (Command == CommandHeartbeat)
	{
		return;
	}

	if (Command == CommandCharacterBootstrap)
	{
		mmo::CharacterBootstrapResult Result{};
		const std::span<const std::uint8_t> Bytes(
			reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
			static_cast<std::size_t>(Payload.Num()));
		if (mmo::wire::DecodeCharacterBootstrapResult(Bytes, Result)
			== mmo::wire::DecodeStatus::Success
			&& TakePendingDomainRequest(Command, Result.request_id))
		{
			if (Result.succeeded())
			{
				FString ApplyError;
				UMMOClientStateSubsystem* State = GetGameInstance()
					? GetGameInstance()->GetSubsystem<UMMOClientStateSubsystem>()
					: nullptr;
				if (!State || !State->ApplyCharacterBootstrap(Result, ApplyError))
				{
					LastError = State ? ApplyError : TEXT("MMO client state subsystem is unavailable.");
					UE_LOG(LogMMONetwork, Error, TEXT("Decoded bootstrap could not be applied: %s"), *LastError);
				}
			}
			OnCharacterBootstrapReceived.Broadcast(Result);
		}
		else
		{
			UE_LOG(LogMMONetwork, Error, TEXT("MMO character bootstrap response is invalid or unsolicited."));
		}
		return;
	}
	else if (Command == CommandEquipItem)
	{
		mmo::EquipItemResult Result{};
		const std::span<const std::uint8_t> Bytes(
			reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
			static_cast<std::size_t>(Payload.Num()));
		if (mmo::wire::DecodeEquipItemResult(Bytes, Result)
			== mmo::wire::DecodeStatus::Success
			&& TakePendingDomainRequest(Command, Result.request_id))
		{
			if (Result.succeeded())
			{
				FString ApplyError;
				UMMOClientStateSubsystem* State = GetGameInstance()
					? GetGameInstance()->GetSubsystem<UMMOClientStateSubsystem>()
					: nullptr;
				if (!State || !State->ApplyEquipItemResult(Result, ApplyError))
				{
					LastError = State ? ApplyError : TEXT("MMO client state subsystem is unavailable.");
					UE_LOG(LogMMONetwork, Error, TEXT("Decoded equip result could not be applied: %s"), *LastError);
				}
			}
			OnEquipItemResultReceived.Broadcast(Result);
		}
		else
		{
			UE_LOG(LogMMONetwork, Error, TEXT("MMO equip item response is invalid or unsolicited."));
		}
		return;
	}
	else if (Command == CommandSkillCast)
	{
		mmo::skill_wire::SkillCastWireResult Result;
		const std::span<const std::uint8_t> Bytes(
			reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
			static_cast<std::size_t>(Payload.Num()));
		if (!mmo::skill_wire::DecodeSkillCastResult(Bytes, Result))
		{
			UE_LOG(LogMMONetwork, Error, TEXT("MMO skill cast response is malformed."));
			return;
		}
		const FPendingDomainRequest* Pending = PendingDomainRequests.Find(Result.request_id.value);
		FPendingSkillCast* PendingCast = PendingSkillCasts.Find(Result.request_id.value);
		if (!Pending || Pending->Command != CommandSkillCast || !PendingCast
			|| PendingCast->Command.skill_id != Result.skill_id)
		{
			UE_LOG(LogMMONetwork, Error, TEXT("MMO skill cast response is unsolicited or mismatched."));
			return;
		}
		if (!IsValidSkillPhaseTransition(PendingCast->LastPhase, Result.phase)
			|| (Result.phase == mmo::SkillCastPhase::Rejected && PendingCast->CastId.isValid())
			|| (Result.phase != mmo::SkillCastPhase::Rejected
				&& PendingCast->CastId.isValid() && PendingCast->CastId != Result.cast_id))
		{
			UE_LOG(LogMMONetwork, Error, TEXT("MMO skill cast response regressed or changed cast id."));
			return;
		}
		if (Result.phase != mmo::SkillCastPhase::Rejected && !PendingCast->CastId.isValid())
		{
			PendingCast->CastId = Result.cast_id;
		}
		PendingCast->LastPhase = Result.phase;
		Result.original_target = PendingCast->Command.target;
		OnSkillCastResultReceived.Broadcast(Result);

		const bool bTerminal = IsTerminalSkillPhase(Result.phase);
		if (bTerminal)
		{
			PendingDomainRequests.Remove(Result.request_id.value);
			PendingSkillCasts.Remove(Result.request_id.value);
		}
		return;
	}
	else if (Command == CommandSkillBook)
	{
		mmo::skill_wire::SkillBookWireResult Result;
		const std::span<const std::uint8_t> Bytes(
			reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
			static_cast<std::size_t>(Payload.Num()));
		if (!mmo::skill_wire::DecodeSkillBookResult(Bytes, Result)
			|| !TakePendingDomainRequest(Command, Result.request_id))
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO skill book response is malformed or unsolicited."));
			return;
		}
		if (Result.succeeded())
		{
			const UConfigManager* Config = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
			UMMOCharacterGameplayStateSubsystem* State = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UMMOCharacterGameplayStateSubsystem>()
				: nullptr;
			FString ApplyError;
			if (!Config || !State || !State->ApplySkillBookSnapshot(Result,
				Config->GetYijianSkillCatalogFingerprint(), ApplyError))
			{
				LastError = !ApplyError.IsEmpty() ? ApplyError
					: TEXT("MMO skill state subsystem or catalog is unavailable.");
				UE_LOG(LogMMONetwork, Error,
					TEXT("Decoded skill book could not be applied: %s"), *LastError);
			}
			else
			{
				LastError.Reset();
			}
		}
		else
		{
			LastError = FString::Printf(TEXT("Skill book rejected (code %u)."),
				static_cast<uint8>(Result.code));
		}
		OnSkillBookResultReceived.Broadcast(Result);
		return;
	}

	OnFrameReceived.Broadcast(Command, Payload);
}

bool UMMONetworkSubsystem::QueueDomainRequest(
	uint16 Command,
	mmo::RequestId RequestId,
	TConstArrayView<uint8> IntentPayload)
{
	for (const TPair<uint64, FPendingDomainRequest>& Pending : PendingDomainRequests)
	{
		if (Pending.Value.Command == Command)
		{
			LastError = TEXT("An MMO domain request of this type is already pending.");
			return false;
		}
	}

	std::vector<std::uint8_t> Envelope;
	const std::span<const std::uint8_t> Intent(
		reinterpret_cast<const std::uint8_t*>(IntentPayload.GetData()),
		static_cast<std::size_t>(IntentPayload.Num()));
	if (!mmo::wire::EncodeRequestEnvelope(RequestId, Intent, Envelope))
	{
		return false;
	}
	if (!QueueFrame(
		Command,
		TConstArrayView<uint8>(
			reinterpret_cast<const uint8*>(Envelope.data()),
			static_cast<int32>(Envelope.size()))))
	{
		return false;
	}
	PendingDomainRequests.Add(
		RequestId.value,
		FPendingDomainRequest{
			Command,
			FPlatformTime::Seconds() + GetDefault<UMMOClientSettings>()->DomainRequestTimeoutSeconds});
	return true;
}

bool UMMONetworkSubsystem::TakePendingDomainRequest(uint16 Command, mmo::RequestId RequestId)
{
	const FPendingDomainRequest* Pending = PendingDomainRequests.Find(RequestId.value);
	if (Pending == nullptr || Pending->Command != Command)
	{
		return false;
	}
	PendingDomainRequests.Remove(RequestId.value);
	return true;
}

void UMMONetworkSubsystem::ExpireDomainRequests(double CurrentTimeSeconds)
{
	TArray<uint64> ExpiredRequestIds;
	for (const TPair<uint64, FPendingDomainRequest>& Pending : PendingDomainRequests)
	{
		if (CurrentTimeSeconds >= Pending.Value.DeadlineSeconds)
		{
			ExpiredRequestIds.Add(Pending.Key);
		}
	}

	for (uint64 RequestId : ExpiredRequestIds)
	{
		const FPendingDomainRequest* Found = PendingDomainRequests.Find(RequestId);
		if (Found == nullptr) continue;
		const FPendingDomainRequest Pending = *Found;
		PendingDomainRequests.Remove(RequestId);
		if (Pending.Command == CommandCharacterBootstrap)
		{
			mmo::CharacterBootstrapResult Result{};
			Result.request_id = mmo::RequestId{RequestId};
			Result.code = mmo::ResultCode::InternalError;
			Result.reason_key = "request_timeout";
			OnCharacterBootstrapReceived.Broadcast(Result);
		}
		else if (Pending.Command == CommandEquipItem)
		{
			mmo::EquipItemResult Result{};
			Result.request_id = mmo::RequestId{RequestId};
			Result.code = mmo::ItemCommandResultCode::InternalError;
			Result.reason_key = "request_timeout";
			OnEquipItemResultReceived.Broadcast(Result);
		}
		else if (Pending.Command == CommandSkillCast)
		{
			if (const FPendingSkillCast* PendingCast = PendingSkillCasts.Find(RequestId))
			{
				mmo::skill_wire::SkillCastWireResult Result;
				Result.request_id = mmo::RequestId{RequestId};
				Result.skill_id = PendingCast->Command.skill_id;
				Result.phase = mmo::SkillCastPhase::Rejected;
				Result.failure_reason = mmo::SkillCastFailureReason::ServerBusy;
				Result.original_target = PendingCast->Command.target;
				Result.synthetic_failure = true;
				OnSkillCastResultReceived.Broadcast(Result);
			}
			PendingSkillCasts.Remove(RequestId);
		}
		else if (Pending.Command == CommandSkillBook)
		{
			mmo::skill_wire::SkillBookWireResult Result;
			Result.request_id = mmo::RequestId{RequestId};
			Result.code = mmo::skill_wire::SkillBookResultCode::ServerBusy;
			Result.synthetic_failure = true;
			OnSkillBookResultReceived.Broadcast(Result);
		}
	}
}

void UMMONetworkSubsystem::FailPendingDomainRequests(const char* ReasonKey)
{
	TMap<uint64, FPendingDomainRequest> PendingRequests = MoveTemp(PendingDomainRequests);
	PendingDomainRequests.Reset();
	for (const TPair<uint64, FPendingDomainRequest>& Pending : PendingRequests)
	{
		if (Pending.Value.Command == CommandCharacterBootstrap)
		{
			mmo::CharacterBootstrapResult Result{};
			Result.request_id = mmo::RequestId{Pending.Key};
			Result.code = mmo::ResultCode::InternalError;
			Result.reason_key = ReasonKey;
			OnCharacterBootstrapReceived.Broadcast(Result);
		}
		else if (Pending.Value.Command == CommandEquipItem)
		{
			mmo::EquipItemResult Result{};
			Result.request_id = mmo::RequestId{Pending.Key};
			Result.code = mmo::ItemCommandResultCode::InternalError;
			Result.reason_key = ReasonKey;
			OnEquipItemResultReceived.Broadcast(Result);
		}
		else if (Pending.Value.Command == CommandSkillCast)
		{
			if (const FPendingSkillCast* PendingCast = PendingSkillCasts.Find(Pending.Key))
			{
				mmo::skill_wire::SkillCastWireResult Result;
				Result.request_id = mmo::RequestId{Pending.Key};
				Result.skill_id = PendingCast->Command.skill_id;
				Result.phase = mmo::SkillCastPhase::Rejected;
				Result.failure_reason = mmo::SkillCastFailureReason::ServerBusy;
				Result.original_target = PendingCast->Command.target;
				Result.synthetic_failure = true;
				OnSkillCastResultReceived.Broadcast(Result);
			}
			PendingSkillCasts.Remove(Pending.Key);
		}
		else if (Pending.Value.Command == CommandSkillBook)
		{
			mmo::skill_wire::SkillBookWireResult Result;
			Result.request_id = mmo::RequestId{Pending.Key};
			Result.code = FCStringAnsi::Strcmp(ReasonKey, "world_session_not_ready") == 0
				? mmo::skill_wire::SkillBookResultCode::SessionUnavailable
				: mmo::skill_wire::SkillBookResultCode::ServerBusy;
			Result.synthetic_failure = true;
			OnSkillBookResultReceived.Broadcast(Result);
		}
	}
}

mmo::RequestId UMMONetworkSubsystem::AllocateRequestId()
{
	if (NextRequestId == 0 || NextRequestId > static_cast<uint64>(MAX_int64))
	{
		NextRequestId = 1;
	}
	return mmo::RequestId{NextRequestId++};
}

bool UMMONetworkSubsystem::QueueFrame(uint16 Command, TConstArrayView<uint8> Payload)
{
	if (bResettingTransport) return false;
	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	if (Payload.Num() > Settings->MaxFrameBytes - GameProtocol::LegacyWire::HeaderSize
		|| SendQueue.Num() >= MaximumQueuedFrames)
	{
		return false;
	}

	SendQueue.Add(GameProtocol::LegacyWire::EncodeFrame(Command, Payload, ActiveRCode));
	return true;
}

bool UMMONetworkSubsystem::QueueSecurityRequest()
{
	const FString SafeCode = ResolveLegacySafeCode();
	if (SafeCode.IsEmpty())
	{
		LastError = TEXT("MMO_LEGACY_SAFE_CODE is not configured; refusing to send the legacy handshake secret.");
		return false;
	}

	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	const FString HashInput = FString::Printf(TEXT("%s_%u"), *SafeCode, ActiveRCode);
	const FString Hash = FMD5::HashAnsiString(*HashInput);
	FTCHARToUTF8 HashUtf8(*Hash);

	TArray<uint8> Payload;
	Payload.Reserve(4 + 1 + 4 + SecurityHashBytes);
	AppendUInt32LittleEndian(Payload, 0);
	Payload.Add(0);
	AppendUInt32LittleEndian(Payload, static_cast<uint32>(Settings->LegacyProtocolVersion));

	const int32 HashOffset = Payload.AddZeroed(SecurityHashBytes);
	const int32 CopyLength = FMath::Min(HashUtf8.Length(), SecurityHashBytes - 1);
	FMemory::Memcpy(Payload.GetData() + HashOffset, HashUtf8.Get(), CopyLength);
	return QueueFrame(CommandSecurity, Payload);
}

void UMMONetworkSubsystem::QueueHeartbeat(double CurrentTimeSeconds)
{
	TArray<uint8> Payload;
	Payload.Reserve(sizeof(uint64));
	AppendUInt64LittleEndian(Payload, GetUnixTimeMilliseconds());
	if (QueueFrame(CommandHeartbeat, Payload))
	{
		LastHeartbeatSentAtSeconds = CurrentTimeSeconds;
	}
}

void UMMONetworkSubsystem::TransitionTo(EMMONetworkState NewState)
{
	if (ConnectionState == NewState)
	{
		return;
	}

	const EMMONetworkState OldState = ConnectionState;
	ConnectionState = NewState;
	StateEnteredAtSeconds = FPlatformTime::Seconds();
	OnStateChanged.Broadcast(OldState, NewState);
}

void UMMONetworkSubsystem::FailConnection(const FString& Reason, bool bAllowReconnect)
{
	LastError = Reason;
	UE_LOG(LogMMONetwork, Error, TEXT("%s"), *Reason);
	ResetTransport();

	const bool bShouldReconnect = bAllowReconnect
		&& !bManualDisconnect
		&& GetDefault<UMMOClientSettings>()->bAutoReconnect
		&& !DesiredHost.IsEmpty()
		&& DesiredPort > 0;

	if (bShouldReconnect)
	{
		ScheduleReconnect();
	}
	else
	{
		TransitionTo(EMMONetworkState::Disconnected);
	}

	OnConnectionFailure.Broadcast(LastError);
	FinishHandshakeSmokeTest(false);
}

void UMMONetworkSubsystem::ScheduleReconnect()
{
	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	const double DelaySeconds = FMath::Min(
		static_cast<double>(Settings->ReconnectMaximumDelaySeconds),
		static_cast<double>(Settings->ReconnectInitialDelaySeconds) * FMath::Pow(2.0, FMath::Min(ReconnectAttempt, 10)));

	++ReconnectAttempt;
	ReconnectAtSeconds = FPlatformTime::Seconds() + DelaySeconds;
	TransitionTo(EMMONetworkState::Backoff);
}

void UMMONetworkSubsystem::ResetTransport()
{
	if (bResettingTransport) return;
	bResettingTransport = true;
	bWorldSessionReady = false;
	++ResolveGeneration;
	DestroySocket();
	RemoteAddress.Reset();
	ReceiveBuffer.Reset();
	SendQueue.Reset();
	SendQueueOffset = 0;
	ServerId = 0;
	LastReceiveAtSeconds = 0.0;
	LastHeartbeatSentAtSeconds = 0.0;
	ActiveRCode = static_cast<uint8>(FMath::Clamp(GetDefault<UMMOClientSettings>()->LegacyInitialRCode, 0, 255));
	FailPendingDomainRequests("connection_closed");
	bResettingTransport = false;
}

void UMMONetworkSubsystem::DestroySocket()
{
	if (!Socket)
	{
		return;
	}

	Socket->Shutdown(ESocketShutdownMode::ReadWrite);
	Socket->Close();
	if (ISocketSubsystem* SocketSubsystem = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
	{
		SocketSubsystem->DestroySocket(Socket);
	}
	Socket = nullptr;
}

FString UMMONetworkSubsystem::ResolveServerHost() const
{
	FString CommandLineHost;
	if (FParse::Value(FCommandLine::Get(), TEXT("MMOServerHost="), CommandLineHost) && !CommandLineHost.IsEmpty())
	{
		return CommandLineHost;
	}

	const FString EnvironmentHost = FPlatformMisc::GetEnvironmentVariable(TEXT("MMO_SERVER_HOST"));
	return EnvironmentHost.IsEmpty() ? GetDefault<UMMOClientSettings>()->ServerHost : EnvironmentHost;
}

int32 UMMONetworkSubsystem::ResolveServerPort(const TCHAR* EnvironmentVariable, int32 ConfiguredPort) const
{
	const FString EnvironmentPort = FPlatformMisc::GetEnvironmentVariable(EnvironmentVariable);
	if (!EnvironmentPort.IsEmpty())
	{
		const int32 ParsedPort = FCString::Atoi(*EnvironmentPort);
		if (ParsedPort > 0 && ParsedPort <= 65535)
		{
			return ParsedPort;
		}
	}

	return ConfiguredPort;
}

FString UMMONetworkSubsystem::ResolveLegacySafeCode() const
{
	FString CommandLineSafeCode;
	if (FParse::Value(FCommandLine::Get(), TEXT("MMOLegacySafeCode="), CommandLineSafeCode) && !CommandLineSafeCode.IsEmpty())
	{
		return CommandLineSafeCode;
	}

	return FPlatformMisc::GetEnvironmentVariable(TEXT("MMO_LEGACY_SAFE_CODE"));
}

bool UMMONetworkSubsystem::IsWouldBlockError(int32 ErrorCode) const
{
	return ErrorCode == SE_EWOULDBLOCK
		|| ErrorCode == SE_EINPROGRESS
		|| ErrorCode == SE_EALREADY;
}

void UMMONetworkSubsystem::FinishHandshakeSmokeTest(bool bSucceeded)
{
	if (!bHandshakeSmokeTest)
	{
		return;
	}

	FPlatformMisc::RequestExitWithStatus(false, bSucceeded ? 0 : 1, TEXT("MMOHandshakeSmokeTest"));
}
