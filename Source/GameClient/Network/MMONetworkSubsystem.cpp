#include "Network/MMONetworkSubsystem.h"

#include "Network/LegacyWireCodec.h"
#include "Network/MMOClientSettings.h"
#include "Config/ConfigManager.h"
#include "MMO/Domain/MmoWireProtocol.h"
#include "MMO/Domain/SkillEventWireProtocolV2.h"
#include "MMO/MMOCharacterGameplayStateSubsystem.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/Runtime/MMOClientBusinessSubsystem.h"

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
	constexpr uint16 CommandSkillBookMutation =
		mmo::skill_wire::CommandSkillBookMutation;
	constexpr uint16 CommandRuntimeEvents =
		mmo::skill_event_wire::CommandRuntimeEvents;
	constexpr uint16 CommandRuntimeRecovery =
		mmo::skill_event_wire::CommandRuntimeRecovery;
	constexpr uint16 CommandWorldSessionDescriptor =
		mmo::world_session_wire::CommandWorldSessionDescriptor;
	constexpr int32 SecurityHashBytes = 35;
	constexpr int32 MaximumQueuedFrames = 1024;
	constexpr int32 MaximumRuntimeRecoveryAttempts = 3;
	constexpr double RuntimeRecoveryInitialRetryDelaySeconds = 0.5;
	constexpr double RuntimeRecoveryMaximumRetryDelaySeconds = 2.0;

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

	bool TryReadRuntimeSchema(
		const TConstArrayView<uint8> Payload, uint16& OutSchema)
	{
		OutSchema = 0;
		if (Payload.Num() < 2) return false;
		OutSchema = ReadUInt16LittleEndian(Payload, 0);
		return true;
	}

	const TCHAR* SkillBookMutationResultKey(
		const mmo::skill_wire::SkillBookMutationResultCode Code)
	{
		using ECode = mmo::skill_wire::SkillBookMutationResultCode;
		switch (Code)
		{
		case ECode::Success: return TEXT("success");
		case ECode::InvalidRequest: return TEXT("invalid_request");
		case ECode::VersionMismatch: return TEXT("version_mismatch");
		case ECode::SessionUnavailable: return TEXT("session_unavailable");
		case ECode::CatalogMismatch: return TEXT("catalog_mismatch");
		case ECode::CatalogUnavailable: return TEXT("catalog_unavailable");
		case ECode::ServerBusy: return TEXT("server_busy");
		case ECode::RevisionConflict: return TEXT("revision_conflict");
		case ECode::UnknownSkill: return TEXT("unknown_skill");
		case ECode::AlreadyLearned: return TEXT("already_learned");
		case ECode::NotLearned: return TEXT("not_learned");
		case ECode::LevelMismatch: return TEXT("level_mismatch");
		case ECode::DataNotConfirmed: return TEXT("data_not_confirmed");
		case ECode::MaximumLevelReached: return TEXT("maximum_level_reached");
		case ECode::PrerequisiteNotMet: return TEXT("prerequisite_not_met");
		case ECode::InsufficientCost: return TEXT("insufficient_cost");
		case ECode::PersistenceFailed: return TEXT("persistence_failed");
		}
		return TEXT("unknown_result");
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
	ResetRuntimeEventRecovery();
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
		|| !IsRuntimeStreamAvailable()
		|| SkillId <= 0 || SkillId > MAX_uint32)
	{
		LastError = TEXT("Skill cast requires an available authoritative runtime stream and a valid numeric skill id.");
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
	const int64 RequestId = RequestSkillBookInternal();
	if (RequestId != 0)
	{
		ResetSkillBookRetry();
	}
	return RequestId;
}

int64 UMMONetworkSubsystem::RequestLearnSkill(const int64 SkillId)
{
	return RequestSkillBookMutation(
		mmo::skill_wire::SkillBookMutationOperation::Learn, SkillId);
}

int64 UMMONetworkSubsystem::RequestUpgradeSkill(const int64 SkillId)
{
	return RequestSkillBookMutation(
		mmo::skill_wire::SkillBookMutationOperation::Upgrade, SkillId);
}

int64 UMMONetworkSubsystem::RequestSkillBookMutation(
	const mmo::skill_wire::SkillBookMutationOperation Operation,
	const int64 SkillId)
{
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate || !bWorldSessionReady
		|| SkillId <= 0 || SkillId > MAX_uint32)
	{
		LastError = TEXT("Skill learning requires a ready Gate world session and a valid skill id.");
		return 0;
	}
	for (const TPair<uint64, FPendingDomainRequest>& Pending : PendingDomainRequests)
	{
		if (Pending.Value.Command == CommandSkillBookMutation)
		{
			LastError = TEXT("A skill-book mutation is already pending.");
			return 0;
		}
	}

	const UGameInstance* GameInstance = GetGameInstance();
	const UConfigManager* Config = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const UMMOCharacterGameplayStateSubsystem* State = GameInstance
		? GameInstance->GetSubsystem<UMMOCharacterGameplayStateSubsystem>() : nullptr;
	if (!Config || !State || !State->HasSkillBook()
		|| !Config->GetYijianSkillConfigByNumericId(SkillId))
	{
		LastError = TEXT("The authoritative skill book or skill catalog is unavailable.");
		return 0;
	}

	const uint64 CatalogFingerprint = Config->GetYijianSkillCatalogFingerprint();
	const FMMOClientSkillBook SkillBook = State->GetSkillBook();
	if (CatalogFingerprint == 0 || SkillBook.CatalogFingerprint <= 0
		|| static_cast<uint64>(SkillBook.CatalogFingerprint) != CatalogFingerprint
		|| SkillBook.Revision <= 0)
	{
		LastError = TEXT("The authoritative skill book does not match the local catalog.");
		return 0;
	}

	const FMMOClientLearnedSkill* Learned = SkillBook.LearnedSkills.FindByPredicate(
		[SkillId](const FMMOClientLearnedSkill& Entry)
		{
			return Entry.SkillId == SkillId;
		});
	if (Operation == mmo::skill_wire::SkillBookMutationOperation::Learn && Learned)
	{
		LastError = TEXT("The skill is already learned in the authoritative snapshot.");
		return 0;
	}
	if (Operation == mmo::skill_wire::SkillBookMutationOperation::Upgrade
		&& (!Learned || Learned->Level <= 0 || Learned->Level > MAX_uint16))
	{
		LastError = TEXT("The skill must be learned before it can be upgraded.");
		return 0;
	}

	mmo::skill_wire::SkillBookMutationWireRequest Request;
	Request.operation = Operation;
	Request.request_id = AllocateRequestId();
	Request.catalog_fingerprint = CatalogFingerprint;
	Request.expected_skill_book_revision = static_cast<uint64>(SkillBook.Revision);
	Request.skill_id = mmo::SkillId{static_cast<uint32>(SkillId)};
	Request.expected_current_level = Learned
		? static_cast<uint16>(Learned->Level) : 0;
	std::vector<std::uint8_t> Encoded;
	if (!mmo::skill_wire::EncodeSkillBookMutationRequest(Request, Encoded)
		|| !QueueFrame(CommandSkillBookMutation,
			TConstArrayView<uint8>(reinterpret_cast<const uint8*>(Encoded.data()),
				static_cast<int32>(Encoded.size()))))
	{
		LastError = TEXT("Unable to encode or queue the skill-book mutation.");
		return 0;
	}

	PendingDomainRequests.Add(Request.request_id.value,
		FPendingDomainRequest{CommandSkillBookMutation,
			FPlatformTime::Seconds()
				+ GetDefault<UMMOClientSettings>()->DomainRequestTimeoutSeconds});
	FPendingSkillBookMutation Pending;
	Pending.Request = Request;
	Pending.CurrentLearnedAtMs = Learned ? Learned->LearnedAtMs : 0;
	PendingSkillBookMutations.Add(Request.request_id.value, MoveTemp(Pending));
	LastError.Reset();
	return static_cast<int64>(Request.request_id.value);
}

int64 UMMONetworkSubsystem::RequestSkillBookInternal()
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
	if (bRuntimeV2AwaitingSkillBook && RuntimeV2SkillBookRequestFloor == 0)
	{
		RuntimeV2SkillBookRequestFloor = RequestId.value;
	}
	LastError.Reset();
	return static_cast<int64>(RequestId.value);
}

void UMMONetworkSubsystem::RequestSkillBookResyncAfterMutation(
	const double CurrentTimeSeconds,
	const uint64 MutationRequestId,
	const uint64 RequiredSkillBookRevision)
{
	bSkillBookResyncRequired = true;
	SkillBookResyncRequestIdFloor = FMath::Max(
		SkillBookResyncRequestIdFloor, MutationRequestId);
	RequiredSkillBookRevisionAfterMutation = FMath::Max(
		RequiredSkillBookRevisionAfterMutation, RequiredSkillBookRevision);
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate || !bWorldSessionReady)
	{
		return;
	}
	for (const TPair<uint64, FPendingDomainRequest>& Pending : PendingDomainRequests)
	{
		if (Pending.Value.Command == CommandSkillBook)
		{
			return;
		}
	}
	if (RequestSkillBookInternal() == 0)
	{
		ScheduleSkillBookRetry(CurrentTimeSeconds);
	}
}

bool UMMONetworkSubsystem::SetWorldSessionReady(bool bReady)
{
	if (bReady && (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate))
	{
		LastError = TEXT("A world session can only become ready on a connected Gate endpoint.");
		return false;
	}
	const bool bStartingNewWorldSession = bReady && !bWorldSessionReady;
	bWorldSessionReady = bReady;
	if (!bReady)
	{
		ResetSkillBookRetry();
		ResetRuntimeEventRecovery();
		ResetRuntimeSchemaBinding();
		FailPendingDomainRequests("world_session_not_ready");
		// A mutation may have completed just before this boundary, but the next
		// character always performs a fresh skill-book load. Never carry an old
		// character's request/revision floor into the next world session.
		ResetSkillBookMutationResync();
	}
	else
	{
		if (bStartingNewWorldSession)
		{
			// A ready Gate world session establishes a new runtime-event stream.
			// Transport loss alone does not clear this projection; the explicit
			// world-session boundary does, so a fresh stream may begin at sequence 1.
			if (UMMOCombatStateSubsystem* State = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr)
			{
				State->ClearAuthoritativeCombatState();
			}
			ResetRuntimeEventRecovery();
			ResetRuntimeSchemaBinding();
		}
		if (bSkillBookResyncRequired && RequestSkillBookInternal() == 0)
		{
			ScheduleSkillBookRetry(FPlatformTime::Seconds());
		}
	}
	return true;
}

bool UMMONetworkSubsystem::PrepareRuntimeV2WorldSession(
	const int64 CharacterId, const int64 WorldInstanceId)
{
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate || !bWorldSessionReady
		|| CharacterId <= 0 || WorldInstanceId <= 0)
	{
		LastError = TEXT("runtime_v2_world_context_invalid");
		return false;
	}

	ResetRuntimeV2Stream();
	RuntimeV2CharacterId = CharacterId;
	RuntimeV2WorldInstanceId = WorldInstanceId;
	bRuntimeV2AwaitingSkillBook = true;
	LastError.Reset();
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
	TickSkillBookRetry(CurrentTimeSeconds);
	TickRuntimeEventRecovery(CurrentTimeSeconds);
	TickRuntimeV2Stream(CurrentTimeSeconds);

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
	if (Command == CommandWorldSessionDescriptor)
	{
		if (DesiredRole != EEndpointRole::Gate
			|| ConnectionState != EMMONetworkState::Connected)
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO world-session descriptor arrived outside a connected Gate endpoint."));
			return;
		}
		mmo::world_session_wire::WorldSessionDescriptor Descriptor;
		const std::span<const std::uint8_t> Bytes(
			reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
			static_cast<std::size_t>(Payload.Num()));
		if (!mmo::world_session_wire::DecodeWorldSessionDescriptor(
				Bytes, Descriptor)
			|| Descriptor.account_id.value > static_cast<uint64>(MAX_int64)
			|| Descriptor.character_id.value > static_cast<uint64>(MAX_int64)
			|| Descriptor.entity_id.value > static_cast<uint64>(MAX_int64)
			|| Descriptor.world_instance_id.value > static_cast<uint64>(MAX_int64))
		{
			LastError = TEXT("world_session_descriptor_invalid");
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO world-session descriptor is malformed or outside UE id bounds."));
			return;
		}
		LastError.Reset();
		OnWorldSessionDescriptorReceived.Broadcast(Descriptor);
		return;
	}
	if (Command == CommandRuntimeEvents)
	{
		if (DesiredRole != EEndpointRole::Gate || !bWorldSessionReady)
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO runtime skill events arrived outside a ready Gate world session."));
			return;
		}
		uint16 RuntimeSchema = 0;
		const bool bHasRuntimeSchema = TryReadRuntimeSchema(Payload, RuntimeSchema);
		if (bHasRuntimeSchema
			&& RuntimeSchema == mmo::skill_event_wire::v2::SchemaVersion)
		{
			HandleRuntimeV2EventFrame(Payload, CurrentTimeSeconds);
			return;
		}
		if (RuntimeV2CharacterId > 0)
		{
			bRuntimeSchemaBlocked = true;
			LastError = !bHasRuntimeSchema
				? TEXT("runtime_event_schema_missing")
				: TEXT("runtime_event_schema_unsupported");
			TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO runtime event did not match the bound schema-v2 world stream."));
			return;
		}
		if (bRuntimeSchemaBlocked)
		{
			UE_LOG(LogMMONetwork, Warning,
				TEXT("MMO runtime events remain blocked until a new world-session boundary."));
			return;
		}
		if (!bHasRuntimeSchema
			|| RuntimeSchema != mmo::skill_event_wire::SchemaVersion)
		{
			if (UMMOCombatStateSubsystem* State = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr)
			{
				State->CancelRuntimeRecovery();
			}
			bRuntimeSchemaBlocked = true;
			bRuntimeEventRecoveryRequired = true;
			bRuntimeEventRecoveryRetryScheduled = false;
			bRuntimeEventRecoveryDegraded = true;
			RuntimeEventRecoveryRetryAtSeconds = 0.0;
			LastError = !bHasRuntimeSchema
				? TEXT("runtime_event_schema_missing")
				: RuntimeSchema
				== mmo::skill_event_wire::v2::SchemaVersion
				? TEXT("runtime_event_schema_v2_not_bound")
				: TEXT("runtime_event_schema_unsupported");
			if (bHasRuntimeSchema)
			{
				UE_LOG(LogMMONetwork, Error,
					TEXT("MMO runtime skill-event schema %u is not bound; no legacy fallback was attempted."),
					RuntimeSchema);
			}
			else
			{
				UE_LOG(LogMMONetwork, Error,
					TEXT("MMO runtime skill-event payload does not contain a schema; no legacy fallback was attempted."));
			}
			return;
		}
		mmo::skill_event_wire::RuntimeEventBatch Batch;
		const std::span<const std::uint8_t> Bytes(
			reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
			static_cast<std::size_t>(Payload.Num()));
		if (!mmo::skill_event_wire::DecodeRuntimeEventBatch(Bytes, Batch))
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO runtime skill-event batch is malformed."));
			if (!RequestRuntimeEventRecovery(CurrentTimeSeconds))
			{
				UE_LOG(LogMMONetwork, Error,
					TEXT("Unable to queue bounded MMO runtime recovery: %s"),
					*LastError);
			}
			return;
		}
		UMMOCombatStateSubsystem* State = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr;
		if (!State)
		{
			LastError = TEXT("MMO combat state subsystem is unavailable.");
			UE_LOG(LogMMONetwork, Error, TEXT("%s"), *LastError);
			return;
		}
		FString ApplyError;
		const EMMORuntimeEventBatchApplyResult ApplyResult =
			State->ApplyRuntimeEventBatch(Batch, ApplyError);
		if (ApplyResult == EMMORuntimeEventBatchApplyResult::Applied
			|| ApplyResult == EMMORuntimeEventBatchApplyResult::IgnoredOld)
		{
			return;
		}
		UE_LOG(LogMMONetwork, Warning,
			TEXT("MMO runtime skill-event batch was not applied: %s"), *ApplyError);
		if (!RequestRuntimeEventRecovery(CurrentTimeSeconds))
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("Unable to queue MMO runtime recovery: %s"), *LastError);
		}
		return;
	}
	if (Command == CommandRuntimeRecovery)
	{
		if (DesiredRole != EEndpointRole::Gate || !bWorldSessionReady)
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO runtime recovery arrived outside a ready Gate world session."));
			return;
		}
		uint16 RuntimeSchema = 0;
		const bool bHasRuntimeSchema = TryReadRuntimeSchema(Payload, RuntimeSchema);
		if (bHasRuntimeSchema
			&& RuntimeSchema == mmo::skill_event_wire::v2::SchemaVersion)
		{
			HandleRuntimeV2RecoveryFrame(Payload, CurrentTimeSeconds);
			return;
		}
		if (RuntimeV2CharacterId > 0)
		{
			bRuntimeSchemaBlocked = true;
			LastError = !bHasRuntimeSchema
				? TEXT("runtime_recovery_schema_missing")
				: TEXT("runtime_recovery_schema_unsupported");
			TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO runtime recovery did not match the bound schema-v2 world stream."));
			return;
		}
		if (bRuntimeSchemaBlocked)
		{
			UE_LOG(LogMMONetwork, Warning,
				TEXT("MMO runtime recovery remains blocked until a new world-session boundary."));
			return;
		}
		if (!bHasRuntimeSchema
			|| RuntimeSchema != mmo::skill_event_wire::SchemaVersion)
		{
			if (UMMOCombatStateSubsystem* State = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr)
			{
				State->CancelRuntimeRecovery();
			}
			bRuntimeSchemaBlocked = true;
			bRuntimeEventRecoveryRequired = true;
			bRuntimeEventRecoveryRetryScheduled = false;
			bRuntimeEventRecoveryDegraded = true;
			RuntimeEventRecoveryRetryAtSeconds = 0.0;
			LastError = !bHasRuntimeSchema
				? TEXT("runtime_recovery_schema_missing")
				: RuntimeSchema
				== mmo::skill_event_wire::v2::SchemaVersion
				? TEXT("runtime_recovery_schema_v2_not_bound")
				: TEXT("runtime_recovery_schema_unsupported");
			if (bHasRuntimeSchema)
			{
				UE_LOG(LogMMONetwork, Error,
					TEXT("MMO runtime recovery schema %u is not bound; no legacy fallback was attempted."),
					RuntimeSchema);
			}
			else
			{
				UE_LOG(LogMMONetwork, Error,
					TEXT("MMO runtime recovery payload does not contain a schema; no legacy fallback was attempted."));
			}
			return;
		}
		mmo::skill_event_wire::RecoverySnapshot Snapshot;
		const std::span<const std::uint8_t> Bytes(
			reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
			static_cast<std::size_t>(Payload.Num()));
		if (!mmo::skill_event_wire::DecodeRecoverySnapshot(Bytes, Snapshot))
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO runtime recovery response is malformed."));
			return;
		}
		UMMOCombatStateSubsystem* State = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr;
		FMMOClientRuntimeRecoveryApplied Applied;
		FString ApplyError;
		if (!State || !State->ApplyRuntimeRecoverySnapshot(
			Snapshot, Applied, ApplyError))
		{
			LastError = State ? ApplyError
				: TEXT("MMO combat state subsystem is unavailable.");
			UE_LOG(LogMMONetwork, Warning,
				TEXT("MMO runtime recovery was not applied: %s"), *LastError);
			if (State && !State->HasPendingRuntimeRecovery())
			{
				ScheduleRuntimeEventRecoveryRetry(CurrentTimeSeconds);
			}
			return;
		}
		LastError.Reset();
		ResetRuntimeEventRecovery();
		OnRuntimeRecoveryApplied.Broadcast(Applied);
		OnRuntimeRecoverySkillEnergyReceived.Broadcast(
			Applied.RemainingSkillEnergy);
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
		if (Result.phase == mmo::SkillCastPhase::Rejected
			&& Result.failure_reason == mmo::SkillCastFailureReason::ServerBusy)
		{
			ScheduleSkillBookRetry(CurrentTimeSeconds);
		}

		const bool bTerminal = IsTerminalSkillPhase(Result.phase);
		if (bTerminal)
		{
			PendingDomainRequests.Remove(Result.request_id.value);
			PendingSkillCasts.Remove(Result.request_id.value);
		}
		return;
	}
	else if (Command == CommandSkillBookMutation)
	{
		mmo::skill_wire::SkillBookMutationWireResult Result;
		const std::span<const std::uint8_t> Bytes(
			reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
			static_cast<std::size_t>(Payload.Num()));
		if (!mmo::skill_wire::DecodeSkillBookMutationResult(Bytes, Result))
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO skill-book mutation response is malformed."));
			return;
		}
		const FPendingDomainRequest* PendingDomain =
			PendingDomainRequests.Find(Result.request_id.value);
		const FPendingSkillBookMutation* PendingMutation =
			PendingSkillBookMutations.Find(Result.request_id.value);
		if (!PendingDomain || PendingDomain->Command != CommandSkillBookMutation
			|| !PendingMutation
			|| PendingMutation->Request.operation != Result.operation
			|| PendingMutation->Request.skill_id != Result.skill_id)
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO skill-book mutation response is unsolicited or mismatched."));
			return;
		}

		const mmo::skill_wire::SkillBookMutationWireRequest& Request =
			PendingMutation->Request;
		const bool bCatalogMismatch = Result.code
			== mmo::skill_wire::SkillBookMutationResultCode::CatalogMismatch;
		const bool bFingerprintValid = bCatalogMismatch
			? Result.catalog_fingerprint != Request.catalog_fingerprint
			: Result.catalog_fingerprint == Request.catalog_fingerprint;
		bool bSuccessStateValid = true;
		if (Result.succeeded())
		{
			const uint16 ExpectedLevel = Request.operation
				== mmo::skill_wire::SkillBookMutationOperation::Learn
				? 1
				: (Request.expected_current_level < MAX_uint16
					? static_cast<uint16>(Request.expected_current_level + 1) : 0);
			bSuccessStateValid = Request.expected_skill_book_revision < MAX_uint64
				&& Result.authoritative_skill_book_revision
					== Request.expected_skill_book_revision + 1
				&& ExpectedLevel != 0 && Result.result_level == ExpectedLevel;
		}
		if (!bFingerprintValid || !bSuccessStateValid)
		{
			UE_LOG(LogMMONetwork, Error,
				TEXT("MMO skill-book mutation response contradicts the correlated request."));
			return;
		}

		PendingDomainRequests.Remove(Result.request_id.value);
		PendingSkillBookMutations.Remove(Result.request_id.value);
		if (Result.succeeded())
		{
			LastError.Reset();
		}
		else
		{
			LastError = FString::Printf(TEXT("Skill-book mutation rejected: %s."),
				SkillBookMutationResultKey(Result.code));
		}
		OnSkillBookMutationResultReceived.Broadcast(Result);

		const bool bNeedsAuthoritativeResync =
			mmo::skill_wire::RequiresAuthoritativeSkillBookResync(Result.code);
		if (bNeedsAuthoritativeResync)
		{
			RequestSkillBookResyncAfterMutation(
				CurrentTimeSeconds,
				Result.request_id.value,
				Result.authoritative_skill_book_revision);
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
		const bool bResyncRequestIsFresh = !bSkillBookResyncRequired
			|| Result.request_id.value > SkillBookResyncRequestIdFloor;
		const bool bResyncRevisionSatisfied = !bSkillBookResyncRequired
			|| RequiredSkillBookRevisionAfterMutation == 0
			|| (Result.succeeded()
				&& Result.skill_book_revision
					>= RequiredSkillBookRevisionAfterMutation);
		const bool bSatisfiesMutationResync = bResyncRequestIsFresh
			&& bResyncRevisionSatisfied;
		const bool bNeedsPostResponseRefresh = bSkillBookResyncRequired
			&& !bResyncRequestIsFresh;
		bool bSnapshotApplied = false;
		if (Result.succeeded())
		{
			ResetSkillBookRetry();
			const UConfigManager* Config = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
			UMMOCharacterGameplayStateSubsystem* State = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UMMOCharacterGameplayStateSubsystem>()
				: nullptr;
			const UMMOClientBusinessSubsystem* Runtime = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UMMOClientBusinessSubsystem>()
				: nullptr;
			const FMMOClientSessionContext Session = Runtime
				? Runtime->GetSessionContext() : FMMOClientSessionContext{};
			FString ApplyError;
			if (!Config || !State || !Runtime
				|| Session.Phase != EMMOClientSessionPhase::InWorld
				|| !State->ApplySkillBookSnapshot(Result,
					Config->GetYijianSkillCatalogFingerprint(),
					Session.CharacterId, Session.EntityId, ApplyError))
			{
				LastError = !ApplyError.IsEmpty() ? ApplyError
					: TEXT("MMO skill state subsystem or catalog is unavailable.");
				UE_LOG(LogMMONetwork, Error,
					TEXT("Decoded skill book could not be applied: %s"), *LastError);
			}
			else
			{
				bSnapshotApplied = true;
				LastError.Reset();
				if (bSatisfiesMutationResync)
				{
					bSkillBookResyncRequired = false;
					SkillBookResyncRequestIdFloor = 0;
					RequiredSkillBookRevisionAfterMutation = 0;
				}
				else if (bResyncRequestIsFresh)
				{
					ScheduleSkillBookRetry(CurrentTimeSeconds);
				}
			}
		}
		else
		{
			LastError = FString::Printf(TEXT("Skill book rejected (code %u)."),
				static_cast<uint8>(Result.code));
			if (Result.code == mmo::skill_wire::SkillBookResultCode::ServerBusy)
			{
				ScheduleSkillBookRetry(CurrentTimeSeconds);
			}
			else if (!bSkillBookResyncRequired)
			{
				ResetSkillBookRetry();
			}
		}
		OnSkillBookResultReceived.Broadcast(Result);
		if (bSnapshotApplied)
		{
			TryBindRuntimeV2FromSkillBook(Result, CurrentTimeSeconds);
			OnSkillBookSnapshotApplied.Broadcast(Result);
		}
		if (bNeedsPostResponseRefresh)
		{
			ResetSkillBookRetry();
			RequestSkillBookResyncAfterMutation(
				CurrentTimeSeconds,
				SkillBookResyncRequestIdFloor,
				RequiredSkillBookRevisionAfterMutation);
		}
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

bool UMMONetworkSubsystem::ScheduleSkillBookRetry(double CurrentTimeSeconds)
{
	if (bSkillBookRetryScheduled)
	{
		return true;
	}
	if (bResettingTransport
		|| ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate || !bWorldSessionReady)
	{
		return false;
	}

	const UMMOClientSettings* Settings = GetDefault<UMMOClientSettings>();
	if (SkillBookRetryWindowEndsAtSeconds <= 0.0)
	{
		SkillBookRetryWindowEndsAtSeconds = CurrentTimeSeconds
			+ FMath::Max(1.0,
				static_cast<double>(Settings->SkillBookBusyRetryWindowSeconds));
	}
	if (SkillBookRetryCount >= Settings->SkillBookBusyRetryLimit
		|| CurrentTimeSeconds >= SkillBookRetryWindowEndsAtSeconds)
	{
		LastError = TEXT("Skill book remained unavailable after bounded automatic retries.");
		UE_LOG(LogMMONetwork, Warning,
			TEXT("MMO skill book retry budget exhausted after %d attempts."),
			SkillBookRetryCount);
		return false;
	}

	const double InitialDelay = FMath::Max(
		0.05, static_cast<double>(Settings->SkillBookBusyRetryInitialDelaySeconds));
	const double MaximumDelay = FMath::Max(
		InitialDelay, static_cast<double>(Settings->SkillBookBusyRetryMaximumDelaySeconds));
	const double Delay = FMath::Min(
		MaximumDelay,
		InitialDelay * FMath::Pow(2.0, FMath::Min(SkillBookRetryCount, 10)));
	++SkillBookRetryCount;
	SkillBookRetryAtSeconds = CurrentTimeSeconds + Delay;
	bSkillBookRetryScheduled = true;
	UE_LOG(LogMMONetwork, Verbose,
		TEXT("Scheduled MMO skill book refresh %d/%d in %.2f seconds."),
		SkillBookRetryCount, Settings->SkillBookBusyRetryLimit, Delay);
	return true;
}

void UMMONetworkSubsystem::TickSkillBookRetry(double CurrentTimeSeconds)
{
	if (!bSkillBookRetryScheduled || CurrentTimeSeconds < SkillBookRetryAtSeconds)
	{
		return;
	}

	bSkillBookRetryScheduled = false;
	SkillBookRetryAtSeconds = 0.0;
	if (RequestSkillBookInternal() == 0)
	{
		UE_LOG(LogMMONetwork, Warning,
			TEXT("Unable to queue scheduled MMO skill book refresh: %s"), *LastError);
		ScheduleSkillBookRetry(CurrentTimeSeconds);
	}
}

void UMMONetworkSubsystem::ResetSkillBookRetry()
{
	bSkillBookRetryScheduled = false;
	SkillBookRetryAtSeconds = 0.0;
	SkillBookRetryWindowEndsAtSeconds = 0.0;
	SkillBookRetryCount = 0;
}

void UMMONetworkSubsystem::ResetSkillBookMutationResync()
{
	bSkillBookResyncRequired = false;
	SkillBookResyncRequestIdFloor = 0;
	RequiredSkillBookRevisionAfterMutation = 0;
}

bool UMMONetworkSubsystem::RuntimeV2IdentityMatches(
	const mmo::skill_event_wire::v2::RuntimeIdentity& Identity) const
{
	return RuntimeV2Identity.isValid()
		&& Identity.session_id == RuntimeV2Identity.session_id
		&& Identity.character_id == RuntimeV2Identity.character_id
		&& Identity.world_instance_id == RuntimeV2Identity.world_instance_id;
}

void UMMONetworkSubsystem::TransitionRuntimeStream(
	const EMMORuntimeStreamState NewState)
{
	if (RuntimeStreamState == NewState) return;
	const EMMORuntimeStreamState OldState = RuntimeStreamState;
	RuntimeStreamState = NewState;
	OnRuntimeStreamStateChanged.Broadcast(OldState, NewState);
}

void UMMONetworkSubsystem::ResetRuntimeV2Stream()
{
	RuntimeV2CharacterId = 0;
	RuntimeV2WorldInstanceId = 0;
	RuntimeV2Identity = {};
	PendingRuntimeV2Request = {};
	PendingRuntimeV2Fragments.clear();
	PendingRuntimeV2RequestDeadlineSeconds = 0.0;
	PendingRuntimeV2FragmentDeadlineSeconds = 0.0;
	RuntimeV2BarrierId = 0;
	RuntimeV2SkillBookRequestFloor = 0;
	bHasPendingRuntimeV2Request = false;
	bRuntimeV2AwaitingSkillBook = false;
	TransitionRuntimeStream(EMMORuntimeStreamState::Unbound);
}

bool UMMONetworkSubsystem::TryBindRuntimeV2FromSkillBook(
	const mmo::skill_wire::SkillBookWireResult& Result,
	const double CurrentTimeSeconds)
{
	if (!bRuntimeV2AwaitingSkillBook || !Result.succeeded()) return false;
	if (RuntimeV2SkillBookRequestFloor == 0
		|| Result.request_id.value < RuntimeV2SkillBookRequestFloor)
	{
		return false;
	}
	if (RuntimeV2CharacterId <= 0 || RuntimeV2WorldInstanceId <= 0
		|| Result.character_id.value
			!= static_cast<uint64>(RuntimeV2CharacterId)
		|| RuntimeStreamState != EMMORuntimeStreamState::Unbound)
	{
		LastError = TEXT("runtime_v2_skill_book_identity_mismatch");
		TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
		return false;
	}

	if (!QueueRuntimeV2RecoveryRequest(
		mmo::skill_event_wire::v2::RecoveryOperation::BindBaseline,
		0,
		CurrentTimeSeconds))
	{
		TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
		return false;
	}
	bRuntimeV2AwaitingSkillBook = false;
	RuntimeV2SkillBookRequestFloor = 0;
	return true;
}

bool UMMONetworkSubsystem::QueueRuntimeV2RecoveryRequest(
	const mmo::skill_event_wire::v2::RecoveryOperation Operation,
	const uint64 BarrierId,
	const double CurrentTimeSeconds)
{
	using namespace mmo::skill_event_wire::v2;
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate || !bWorldSessionReady
		|| RuntimeV2CharacterId <= 0 || RuntimeV2WorldInstanceId <= 0
		|| bHasPendingRuntimeV2Request
		|| !FMath::IsFinite(CurrentTimeSeconds))
	{
		LastError = TEXT("runtime_v2_request_context_invalid");
		return false;
	}
	if (Operation == RecoveryOperation::BindBaseline && BarrierId != 0)
	{
		LastError = TEXT("runtime_v2_world_barrier_requires_new_entry");
		return false;
	}

	RecoveryRequest Request;
	Request.operation = Operation;
	Request.request_id = AllocateRequestId();
	if (Operation == RecoveryOperation::BindBaseline)
	{
		Request.identity.character_id =
			mmo::CharacterId{static_cast<uint64>(RuntimeV2CharacterId)};
		Request.identity.world_instance_id =
			mmo::WorldInstanceId{static_cast<uint64>(RuntimeV2WorldInstanceId)};
		Request.barrier_id = 0;
	}
	else
	{
		UMMOCombatStateSubsystem* State = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr;
		if (!State || !RuntimeV2Identity.isValid()
			|| State->GetLastEventSequence() < 0
			|| State->GetLastRuntimeRevision() == 0)
		{
			LastError = TEXT("runtime_v2_recovery_cursor_invalid");
			return false;
		}
		Request.identity = RuntimeV2Identity;
		Request.last_applied_sequence =
			static_cast<uint64>(State->GetLastEventSequence());
		Request.known_runtime_revision = State->GetLastRuntimeRevision();
	}

	std::vector<std::uint8_t> Encoded;
	if (!EncodeRecoveryRequest(Request, Encoded)
		|| !QueueFrame(CommandRuntimeRecovery,
			TConstArrayView<uint8>(
				reinterpret_cast<const uint8*>(Encoded.data()),
				static_cast<int32>(Encoded.size()))))
	{
		LastError = TEXT("runtime_v2_request_queue_failed");
		return false;
	}

	PendingRuntimeV2Request = Request;
	bHasPendingRuntimeV2Request = true;
	PendingRuntimeV2RequestDeadlineSeconds = CurrentTimeSeconds
		+ GetDefault<UMMOClientSettings>()->DomainRequestTimeoutSeconds;
	TransitionRuntimeStream(Operation == RecoveryOperation::BindBaseline
		? EMMORuntimeStreamState::Binding
		: EMMORuntimeStreamState::Recovering);
	LastError.Reset();
	return true;
}

bool UMMONetworkSubsystem::BeginRuntimeV2GapRecovery(
	const double CurrentTimeSeconds, const TCHAR* ReasonKey)
{
	PendingRuntimeV2Fragments.clear();
	PendingRuntimeV2FragmentDeadlineSeconds = 0.0;
	LastError = ReasonKey;
	if (bHasPendingRuntimeV2Request) return true;
	if (!QueueRuntimeV2RecoveryRequest(
		mmo::skill_event_wire::v2::RecoveryOperation::RecoverGap,
		0,
		CurrentTimeSeconds))
	{
		TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
		return false;
	}
	return true;
}

void UMMONetworkSubsystem::HandleRuntimeV2EventFrame(
	const TArray<uint8>& Payload, const double CurrentTimeSeconds)
{
	using namespace mmo::skill_event_wire::v2;
	if (RuntimeV2CharacterId <= 0 || RuntimeV2WorldInstanceId <= 0
		|| !RuntimeV2Identity.isValid())
	{
		bRuntimeSchemaBlocked = true;
		LastError = TEXT("runtime_v2_world_unbound");
		TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
		UE_LOG(LogMMONetwork, Error,
			TEXT("MMO schema-v2 runtime events arrived before baseline binding."));
		return;
	}
	if (RuntimeStreamState != EMMORuntimeStreamState::Available
		&& !(RuntimeStreamState == EMMORuntimeStreamState::Recovering
			&& !PendingRuntimeV2Fragments.empty()
			&& !bHasPendingRuntimeV2Request))
	{
		UE_LOG(LogMMONetwork, Warning,
			TEXT("MMO schema-v2 runtime event ignored while stream state is %u."),
			static_cast<uint8>(RuntimeStreamState));
		return;
	}

	RuntimeEventBatch Batch;
	const std::span<const std::uint8_t> Bytes(
		reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
		static_cast<std::size_t>(Payload.Num()));
	if (!DecodeRuntimeEventBatch(Bytes, Batch))
	{
		BeginRuntimeV2GapRecovery(
			CurrentTimeSeconds, TEXT("runtime_v2_fragment_invalid"));
		return;
	}
	if (!RuntimeV2IdentityMatches(Batch.identity))
	{
		PendingRuntimeV2Fragments.clear();
		PendingRuntimeV2FragmentDeadlineSeconds = 0.0;
		LastError = TEXT("runtime_v2_event_identity_mismatch");
		TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
		return;
	}

	if (PendingRuntimeV2Fragments.empty())
	{
		if (Batch.fragment_index != 0)
		{
			BeginRuntimeV2GapRecovery(
				CurrentTimeSeconds, TEXT("runtime_v2_fragment_out_of_order"));
			return;
		}
	}
	else
	{
		const RuntimeEventBatch& First = PendingRuntimeV2Fragments.front();
		const uint16 ExpectedIndex = static_cast<uint16>(
			PendingRuntimeV2Fragments.size());
		if (Batch.fragment_index != ExpectedIndex
			|| Batch.identity.session_id != First.identity.session_id
			|| Batch.identity.character_id != First.identity.character_id
			|| Batch.identity.world_instance_id != First.identity.world_instance_id
			|| Batch.base_runtime_revision != First.base_runtime_revision
			|| Batch.runtime_revision != First.runtime_revision
			|| Batch.first_sequence != First.first_sequence
			|| Batch.latest_sequence != First.latest_sequence
			|| Batch.server_timestamp_ms != First.server_timestamp_ms
			|| Batch.fragment_count != First.fragment_count
			|| Batch.total_event_count != First.total_event_count)
		{
			BeginRuntimeV2GapRecovery(
				CurrentTimeSeconds, TEXT("runtime_v2_fragment_out_of_order"));
			return;
		}
	}

	PendingRuntimeV2Fragments.push_back(MoveTemp(Batch));
	PendingRuntimeV2FragmentDeadlineSeconds = CurrentTimeSeconds
		+ GetDefault<UMMOClientSettings>()->RuntimeFragmentTimeoutSeconds;
	TransitionRuntimeStream(EMMORuntimeStreamState::Recovering);
	const RuntimeEventBatch& First = PendingRuntimeV2Fragments.front();
	if (PendingRuntimeV2Fragments.size() < First.fragment_count) return;

	RuntimeEventTransaction Transaction;
	const std::span<const RuntimeEventBatch> Fragments(
		PendingRuntimeV2Fragments.data(), PendingRuntimeV2Fragments.size());
	if (!AssembleRuntimeEventTransaction(Fragments, Transaction))
	{
		BeginRuntimeV2GapRecovery(
			CurrentTimeSeconds, TEXT("runtime_v2_transaction_invalid"));
		return;
	}
	PendingRuntimeV2Fragments.clear();
	PendingRuntimeV2FragmentDeadlineSeconds = 0.0;

	UMMOCombatStateSubsystem* CombatState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr;
	const UMMOCharacterGameplayStateSubsystem* GameplayState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOCharacterGameplayStateSubsystem>()
		: nullptr;
	FString ApplyError;
	const EMMORuntimeEventBatchApplyResult ApplyResult =
		CombatState && GameplayState && GameplayState->HasSkillBook()
		? CombatState->ApplyRuntimeEventTransactionV2(
			Transaction, GameplayState->GetSkillBook(), ApplyError)
		: EMMORuntimeEventBatchApplyResult::Invalid;
	if (ApplyResult == EMMORuntimeEventBatchApplyResult::Applied
		|| ApplyResult == EMMORuntimeEventBatchApplyResult::IgnoredOld)
	{
		LastError.Reset();
		TransitionRuntimeStream(EMMORuntimeStreamState::Available);
		return;
	}
	BeginRuntimeV2GapRecovery(CurrentTimeSeconds,
		ApplyError.IsEmpty() ? TEXT("runtime_v2_projection_unavailable")
			: *ApplyError);
}

void UMMONetworkSubsystem::HandleRuntimeV2RecoveryFrame(
	const TArray<uint8>& Payload, const double CurrentTimeSeconds)
{
	(void)CurrentTimeSeconds;
	using namespace mmo::skill_event_wire::v2;
	RecoveryResponse Response;
	const std::span<const std::uint8_t> Bytes(
		reinterpret_cast<const std::uint8_t*>(Payload.GetData()),
		static_cast<std::size_t>(Payload.Num()));
	if (!DecodeRecoveryResponse(Bytes, Response))
	{
		LastError = TEXT("runtime_v2_recovery_response_invalid");
		PendingRuntimeV2Request = {};
		bHasPendingRuntimeV2Request = false;
		PendingRuntimeV2RequestDeadlineSeconds = 0.0;
		TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
		return;
	}
	if (!bHasPendingRuntimeV2Request)
	{
		LastError = TEXT("runtime_v2_recovery_response_unsolicited");
		UE_LOG(LogMMONetwork, Warning,
			TEXT("Ignored an unsolicited schema-v2 runtime recovery response."));
		return;
	}
	const RecoveryRequest Request = PendingRuntimeV2Request;
	if (!IsValidRecoveryResponseForRequest(Request, Response))
	{
		PendingRuntimeV2Request = {};
		bHasPendingRuntimeV2Request = false;
		PendingRuntimeV2RequestDeadlineSeconds = 0.0;
		LastError = TEXT("runtime_v2_recovery_response_mismatch");
		TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
		return;
	}
	PendingRuntimeV2Request = {};
	bHasPendingRuntimeV2Request = false;
	PendingRuntimeV2RequestDeadlineSeconds = 0.0;

	if (Response.disposition == RecoveryDisposition::BaselineEstablished)
	{
		const UMMOCharacterGameplayStateSubsystem* GameplayState = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOCharacterGameplayStateSubsystem>()
			: nullptr;
		UMMOCombatStateSubsystem* CombatState = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr;
		const FMMOClientSkillBook Book = GameplayState
			? GameplayState->GetSkillBook() : FMMOClientSkillBook{};
		FString ApplyError;
		if (!GameplayState || !GameplayState->HasSkillBook()
			|| Book.CharacterId != RuntimeV2CharacterId
			|| !CombatState
			|| !CombatState->EstablishRuntimeV2Baseline(
				Response.identity, Response.server_runtime_revision, ApplyError))
		{
			LastError = ApplyError.IsEmpty()
				? TEXT("runtime_v2_baseline_apply_failed") : ApplyError;
			TransitionRuntimeStream(RuntimeV2BarrierId != 0
				? EMMORuntimeStreamState::BarrierBlocked
				: EMMORuntimeStreamState::Unavailable);
			return;
		}
		RuntimeV2Identity = Response.identity;
		RuntimeV2BarrierId = 0;
		LastError.Reset();
		TransitionRuntimeStream(EMMORuntimeStreamState::Available);
		return;
	}

	if (Response.disposition == RecoveryDisposition::NoChange)
	{
		const UMMOCombatStateSubsystem* CombatState = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr;
		if (!CombatState
			|| CombatState->GetLastEventSequence() < 0
			|| static_cast<uint64>(CombatState->GetLastEventSequence())
				!= Response.server_sequence
			|| CombatState->GetLastRuntimeRevision()
				!= Response.server_runtime_revision)
		{
			LastError = TEXT("runtime_v2_no_change_cursor_mismatch");
			TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
			return;
		}
		LastError.Reset();
		TransitionRuntimeStream(EMMORuntimeStreamState::Available);
		return;
	}

	if (Response.disposition == RecoveryDisposition::FullResyncBarrier)
	{
		RuntimeV2BarrierId = Response.barrier_id;
		RuntimeV2Identity = {};
		PendingRuntimeV2Fragments.clear();
		PendingRuntimeV2FragmentDeadlineSeconds = 0.0;
		RuntimeV2SkillBookRequestFloor = 0;
		bRuntimeV2AwaitingSkillBook = false;
		if (UMMOCombatStateSubsystem* CombatState = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr)
		{
			CombatState->ClearAuthoritativeCombatState();
		}
		LastError = TEXT("runtime_v2_full_resync_required");
		TransitionRuntimeStream(EMMORuntimeStreamState::BarrierBlocked);
		return;
	}

	LastError = FString::Printf(
		TEXT("runtime_v2_recovery_rejected_%u"),
		static_cast<uint8>(Response.code));
	TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
}

void UMMONetworkSubsystem::TickRuntimeV2Stream(
	const double CurrentTimeSeconds)
{
	if (!PendingRuntimeV2Fragments.empty()
		&& PendingRuntimeV2FragmentDeadlineSeconds > 0.0
		&& CurrentTimeSeconds >= PendingRuntimeV2FragmentDeadlineSeconds)
	{
		BeginRuntimeV2GapRecovery(
			CurrentTimeSeconds, TEXT("runtime_v2_fragment_timeout"));
	}
	if (bHasPendingRuntimeV2Request
		&& PendingRuntimeV2RequestDeadlineSeconds > 0.0
		&& CurrentTimeSeconds >= PendingRuntimeV2RequestDeadlineSeconds)
	{
		PendingRuntimeV2Request = {};
		bHasPendingRuntimeV2Request = false;
		PendingRuntimeV2RequestDeadlineSeconds = 0.0;
		LastError = TEXT("runtime_v2_request_timeout");
		TransitionRuntimeStream(EMMORuntimeStreamState::Unavailable);
	}
}

bool UMMONetworkSubsystem::RequestRuntimeEventRecovery(
	const double CurrentTimeSeconds)
{
	UMMOCombatStateSubsystem* State = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr;
	return RequestRuntimeEventRecovery(CurrentTimeSeconds, State);
}

bool UMMONetworkSubsystem::RequestRuntimeEventRecovery(
	const double CurrentTimeSeconds, UMMOCombatStateSubsystem* State)
{
	if (bResettingTransport || ConnectionState != EMMONetworkState::Connected
		|| DesiredRole != EEndpointRole::Gate || !bWorldSessionReady)
	{
		LastError = TEXT("Runtime recovery requires a ready Gate world session.");
		return false;
	}
	if (bRuntimeSchemaBlocked)
	{
		return false;
	}
	if (!bRuntimeEventRecoveryRequired)
	{
		bRuntimeEventRecoveryRequired = true;
		bRuntimeEventRecoveryRetryScheduled = false;
		bRuntimeEventRecoveryDegraded = false;
		RuntimeEventRecoveryRetryAtSeconds = 0.0;
		RuntimeEventRecoveryAttemptCount = 0;
	}
	if (bRuntimeEventRecoveryDegraded)
	{
		LastError = TEXT("MMO runtime recovery is degraded after bounded retries.");
		return false;
	}
	if (!State)
	{
		LastError = TEXT("MMO combat state subsystem is unavailable.");
		return false;
	}
	if (State->HasPendingRuntimeRecovery())
	{
		return true;
	}
	if (bRuntimeEventRecoveryRetryScheduled)
	{
		return true;
	}
	if (RuntimeEventRecoveryAttemptCount >= MaximumRuntimeRecoveryAttempts)
	{
		bRuntimeEventRecoveryDegraded = true;
		LastError = TEXT("MMO runtime recovery exhausted its bounded retries.");
		return false;
	}

	++RuntimeEventRecoveryAttemptCount;
	const mmo::RequestId RequestId = AllocateRequestId();
	mmo::skill_event_wire::RecoveryRequest Request;
	Request.request_id = RequestId;
	Request.last_applied_sequence =
		static_cast<uint64>(FMath::Max<int64>(0, State->GetLastEventSequence()));
	std::vector<std::uint8_t> Encoded;
	if (!mmo::skill_event_wire::EncodeRecoveryRequest(Request, Encoded))
	{
		LastError = TEXT("Unable to encode the MMO runtime recovery request.");
		ScheduleRuntimeEventRecoveryRetry(CurrentTimeSeconds);
		return false;
	}
	FString RecoveryError;
	const double Deadline = CurrentTimeSeconds
		+ GetDefault<UMMOClientSettings>()->DomainRequestTimeoutSeconds;
	if (!State->BeginRuntimeRecovery(RequestId, Deadline, RecoveryError))
	{
		LastError = RecoveryError;
		ScheduleRuntimeEventRecoveryRetry(CurrentTimeSeconds);
		return false;
	}
	if (!QueueFrame(CommandRuntimeRecovery,
		TConstArrayView<uint8>(reinterpret_cast<const uint8*>(Encoded.data()),
			static_cast<int32>(Encoded.size()))))
	{
		State->CancelRuntimeRecovery();
		LastError = TEXT("Unable to queue the MMO runtime recovery request.");
		ScheduleRuntimeEventRecoveryRetry(CurrentTimeSeconds);
		return false;
	}
	LastError.Reset();
	return true;
}

bool UMMONetworkSubsystem::ScheduleRuntimeEventRecoveryRetry(
	const double CurrentTimeSeconds)
{
	if (!bRuntimeEventRecoveryRequired || bRuntimeEventRecoveryDegraded
		|| !FMath::IsFinite(CurrentTimeSeconds))
	{
		return false;
	}
	if (RuntimeEventRecoveryAttemptCount >= MaximumRuntimeRecoveryAttempts)
	{
		bRuntimeEventRecoveryRetryScheduled = false;
		RuntimeEventRecoveryRetryAtSeconds = 0.0;
		bRuntimeEventRecoveryDegraded = true;
		LastError = TEXT("MMO runtime recovery exhausted its bounded retries.");
		return false;
	}
	const int32 RetryExponent = FMath::Max(
		0, RuntimeEventRecoveryAttemptCount - 1);
	const double DelaySeconds = FMath::Min(
		RuntimeRecoveryMaximumRetryDelaySeconds,
		RuntimeRecoveryInitialRetryDelaySeconds
			* FMath::Pow(2.0, RetryExponent));
	bRuntimeEventRecoveryRetryScheduled = true;
	RuntimeEventRecoveryRetryAtSeconds = CurrentTimeSeconds + DelaySeconds;
	return true;
}

void UMMONetworkSubsystem::TickRuntimeEventRecovery(
	const double CurrentTimeSeconds)
{
	UMMOCombatStateSubsystem* State = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr;
	if (State && State->ExpireRuntimeRecovery(CurrentTimeSeconds))
	{
		LastError = TEXT("MMO runtime recovery request timed out.");
		UE_LOG(LogMMONetwork, Warning, TEXT("%s"), *LastError);
		ScheduleRuntimeEventRecoveryRetry(CurrentTimeSeconds);
	}
	if (bRuntimeEventRecoveryRetryScheduled
		&& CurrentTimeSeconds >= RuntimeEventRecoveryRetryAtSeconds)
	{
		bRuntimeEventRecoveryRetryScheduled = false;
		RuntimeEventRecoveryRetryAtSeconds = 0.0;
		if (!RequestRuntimeEventRecovery(CurrentTimeSeconds))
		{
			UE_LOG(LogMMONetwork, Warning,
				TEXT("MMO runtime recovery retry was not queued: %s"), *LastError);
		}
	}
}

void UMMONetworkSubsystem::ResetRuntimeEventRecovery()
{
	if (UMMOCombatStateSubsystem* State = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOCombatStateSubsystem>() : nullptr)
	{
		State->CancelRuntimeRecovery();
	}
	bRuntimeEventRecoveryRequired = false;
	bRuntimeEventRecoveryRetryScheduled = false;
	bRuntimeEventRecoveryDegraded = false;
	RuntimeEventRecoveryRetryAtSeconds = 0.0;
	RuntimeEventRecoveryAttemptCount = 0;
}

void UMMONetworkSubsystem::ResetRuntimeSchemaBinding()
{
	bRuntimeSchemaBlocked = false;
	ResetRuntimeV2Stream();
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
			ScheduleSkillBookRetry(CurrentTimeSeconds);
		}
		else if (Pending.Command == CommandSkillBookMutation)
		{
			if (const FPendingSkillBookMutation* Mutation =
				PendingSkillBookMutations.Find(RequestId))
			{
				mmo::skill_wire::SkillBookMutationWireResult Result;
				Result.code = mmo::skill_wire::SkillBookMutationResultCode::ServerBusy;
				Result.operation = Mutation->Request.operation;
				Result.request_id = Mutation->Request.request_id;
				Result.catalog_fingerprint = Mutation->Request.catalog_fingerprint;
				Result.authoritative_skill_book_revision =
					Mutation->Request.expected_skill_book_revision;
				Result.skill_id = Mutation->Request.skill_id;
				Result.result_level = Mutation->Request.expected_current_level;
				Result.learned_at_ms = Mutation->CurrentLearnedAtMs;
				Result.synthetic_failure = true;
				LastError = TEXT("Skill-book mutation outcome is unknown after a request timeout.");
				OnSkillBookMutationResultReceived.Broadcast(Result);
			}
			PendingSkillBookMutations.Remove(RequestId);
			RequestSkillBookResyncAfterMutation(
				CurrentTimeSeconds, RequestId);
		}
		else if (Pending.Command == CommandSkillBook)
		{
			mmo::skill_wire::SkillBookWireResult Result;
			Result.request_id = mmo::RequestId{RequestId};
			Result.code = mmo::skill_wire::SkillBookResultCode::ServerBusy;
			Result.synthetic_failure = true;
			OnSkillBookResultReceived.Broadcast(Result);
			ScheduleSkillBookRetry(CurrentTimeSeconds);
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
		else if (Pending.Value.Command == CommandSkillBookMutation)
		{
			if (const FPendingSkillBookMutation* Mutation =
				PendingSkillBookMutations.Find(Pending.Key))
			{
				mmo::skill_wire::SkillBookMutationWireResult Result;
				Result.code = FCStringAnsi::Strcmp(
					ReasonKey, "world_session_not_ready") == 0
					? mmo::skill_wire::SkillBookMutationResultCode::SessionUnavailable
					: mmo::skill_wire::SkillBookMutationResultCode::ServerBusy;
				Result.operation = Mutation->Request.operation;
				Result.request_id = Mutation->Request.request_id;
				Result.catalog_fingerprint = Mutation->Request.catalog_fingerprint;
				Result.authoritative_skill_book_revision =
					Mutation->Request.expected_skill_book_revision;
				Result.skill_id = Mutation->Request.skill_id;
				Result.result_level = Mutation->Request.expected_current_level;
				Result.learned_at_ms = Mutation->CurrentLearnedAtMs;
				Result.synthetic_failure = true;
				OnSkillBookMutationResultReceived.Broadcast(Result);
			}
			PendingSkillBookMutations.Remove(Pending.Key);
			RequestSkillBookResyncAfterMutation(
				FPlatformTime::Seconds(), Pending.Key);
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
	ResetSkillBookRetry();
	ResetRuntimeEventRecovery();
	ResetRuntimeSchemaBinding();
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
	ResetSkillBookMutationResync();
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
