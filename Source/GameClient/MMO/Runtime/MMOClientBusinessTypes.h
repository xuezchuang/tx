#pragma once

#include "CoreMinimal.h"
#include "MMOClientBusinessTypes.generated.h"

UENUM(BlueprintType)
enum class EMMOClientRuntimeMode : uint8
{
	Standalone,
	Online
};

UENUM(BlueprintType)
enum class EMMOClientSessionPhase : uint8
{
	Offline,
	Connecting,
	Authenticating,
	CharacterSelect,
	LoadingWorld,
	InWorld,
	Reconnecting,
	LeavingWorld,
	ShuttingDown
};

UENUM(BlueprintType)
enum class EMMOClientFeatureScope : uint8
{
	Application,
	Account,
	Character,
	World
};

UENUM(BlueprintType)
enum class EMMOClientFeatureStatus : uint8
{
	Registered,
	Initializing,
	Ready,
	Degraded,
	Unavailable
};

UENUM(BlueprintType)
enum class EMMOClientOperationStatus : uint8
{
	Queued,
	Dispatching,
	AwaitingServer,
	Succeeded,
	Failed,
	TimedOut,
	Cancelled
};

UENUM(BlueprintType)
enum class EMMOClientErrorCategory : uint8
{
	None,
	Validation,
	Session,
	Dispatch,
	Transport,
	Protocol,
	Server,
	Timeout,
	Cancelled,
	Internal
};

UENUM(BlueprintType)
enum class EMMOClientResetReason : uint8
{
	WorldTravel,
	CharacterChanged,
	Logout,
	ConnectionLost,
	Manual,
	Shutdown
};

UENUM(BlueprintType)
enum class EMMOClientCommandDispatchResult : uint8
{
	Rejected,
	Completed,
	AwaitingServer
};

UENUM(BlueprintType)
enum class EMMOClientApplyResult : uint8
{
	Applied,
	Duplicate,
	Stale,
	Invalid,
	NeedsResync
};

UENUM(BlueprintType)
enum class EMMOClientViewLoadState : uint8
{
	Inactive,
	Loading,
	Ready,
	Empty,
	Error
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientError
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Business")
	EMMOClientErrorCategory Category = EMMOClientErrorCategory::None;

	// Stable localization/telemetry key. UI should not parse DebugMessage.
	UPROPERTY(BlueprintReadOnly, Category = "MMO|Business")
	FName ReasonKey;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Business")
	FString DebugMessage;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Business")
	int32 ServerCode = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Business")
	bool bRetryable = false;

	bool IsSet() const { return Category != EMMOClientErrorCategory::None; }
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientSessionContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Session")
	EMMOClientRuntimeMode Mode = EMMOClientRuntimeMode::Online;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Session")
	EMMOClientSessionPhase Phase = EMMOClientSessionPhase::Offline;

	// Incremented whenever account/character/world state is invalidated. Async
	// results carrying an older epoch must be ignored by reducers.
	UPROPERTY(BlueprintReadOnly, Category = "MMO|Session")
	int64 SessionEpoch = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Session")
	int64 AccountId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Session")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Session")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Session")
	int64 WorldInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Session")
	int32 ServerId = 0;

	bool operator==(const FMMOClientSessionContext& Other) const
	{
		return Mode == Other.Mode
			&& Phase == Other.Phase
			&& SessionEpoch == Other.SessionEpoch
			&& AccountId == Other.AccountId
			&& CharacterId == Other.CharacterId
			&& EntityId == Other.EntityId
			&& WorldInstanceId == Other.WorldInstanceId
			&& ServerId == Other.ServerId;
	}

	bool operator!=(const FMMOClientSessionContext& Other) const
	{
		return !(*this == Other);
	}
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientFeatureState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Feature")
	FName FeatureId;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Feature")
	EMMOClientFeatureScope Scope = EMMOClientFeatureScope::Application;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Feature")
	EMMOClientFeatureStatus Status = EMMOClientFeatureStatus::Registered;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Feature")
	TArray<FName> Dependencies;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Feature")
	FName LastErrorReason;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientOperation
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	int64 OperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	FName FeatureId;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	FName Action;

	// Optional UI-level de-duplication key, e.g. "mail:42:claim".
	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	FString CorrelationKey;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	EMMOClientOperationStatus Status = EMMOClientOperationStatus::Queued;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	int64 SessionEpoch = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	int64 UpdatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	int64 AuthoritativeRevision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Operation")
	FMMOClientError Error;

	bool IsTerminal() const
	{
		return Status == EMMOClientOperationStatus::Succeeded
			|| Status == EMMOClientOperationStatus::Failed
			|| Status == EMMOClientOperationStatus::TimedOut
			|| Status == EMMOClientOperationStatus::Cancelled;
	}
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientStateChange
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|State")
	FName FeatureId;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|State")
	FName EventType;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|State")
	int64 SessionEpoch = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|State")
	int64 Sequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|State")
	int64 AggregateId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|State")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|State")
	EMMOClientApplyResult Result = EMMOClientApplyResult::Invalid;
};

// Stable ids keep feature/action strings out of UI, adapters and reducers.
struct GAMECLIENT_API FMMOClientFeatureIds
{
	static const FName Character;
	static const FName Inventory;
	static const FName Gameplay;
	static const FName Combat;
	static const FName World;
	static const FName Movement;
	static const FName Social;
	static const FName Community;
	static const FName Economy;
	static const FName Targeting;
};

struct GAMECLIENT_API FMMOClientCommandNames
{
	static const FName InteractNpc;
	static const FName OpenLoot;
	static const FName ClaimLoot;
	static const FName OpenShop;
	static const FName BuyShopOffer;
	static const FName SellItem;
	static const FName MutateQuest;
	static const FName PartyAction;
	static const FName FriendAction;
	static const FName ChatAction;
	static const FName GuildAction;
	static const FName TradeAction;
	static const FName MailAction;
	static const FName AuctionAction;
};
