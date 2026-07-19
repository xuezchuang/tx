#pragma once

#include "CoreMinimal.h"
#include "MMOSocialTypes.generated.h"

UENUM(BlueprintType)
enum class EMMOClientPartyMemberRole : uint8
{
	Member = 0,
	Assistant = 1,
	Leader = 2
};

UENUM(BlueprintType)
enum class EMMOClientPartyMemberPresence : uint8
{
	Offline = 0,
	Online = 1,
	InWorld = 2,
	Disconnected = 3
};

UENUM(BlueprintType)
enum class EMMOClientPartyLootRule : uint8
{
	Personal = 0,
	RoundRobin = 1,
	FreeForAll = 2,
	MasterLoot = 3,
	NeedBeforeGreed = 4
};

UENUM(BlueprintType)
enum class EMMOClientSocialPresence : uint8
{
	Offline = 0,
	Online = 1,
	InWorld = 2,
	Away = 3,
	Busy = 4
};

UENUM(BlueprintType)
enum class EMMOClientFriendRequestDirection : uint8
{
	Incoming = 0,
	Outgoing = 1
};

UENUM(BlueprintType)
enum class EMMOClientPartyAction : uint8
{
	Invite = 0,
	AcceptInvite = 1,
	DeclineInvite = 2,
	Leave = 3,
	Kick = 4,
	PromoteLeader = 5,
	SetLootRule = 6
};

UENUM(BlueprintType)
enum class EMMOClientFriendAction : uint8
{
	Add = 0,
	Remove = 1,
	Block = 2,
	Unblock = 3,
	AcceptRequest = 4,
	DeclineRequest = 5
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientPartyMember
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 ClassId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	EMMOClientPartyMemberRole Role = EMMOClientPartyMemberRole::Member;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	EMMOClientPartyMemberPresence Presence = EMMOClientPartyMemberPresence::Offline;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 MapId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 ZoneId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	float HealthFraction = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	float PrimaryResourceFraction = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientPartyState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 PartyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 LeaderCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	bool bRaid = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int32 MaximumMembers = 5;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	EMMOClientPartyLootRule LootRule = EMMOClientPartyLootRule::Personal;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 LootMasterCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	TArray<FMMOClientPartyMember> Members;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientPartyInvite
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 InviteId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 PartyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 InviterCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	FString InviterName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 InviteeCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 ExpiresAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientFriendEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 ClassId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	EMMOClientSocialPresence Presence = EMMOClientSocialPresence::Offline;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 MapId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 ZoneId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 LastOnlineAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	FString Note;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	bool bFavorite = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientFriendRequest
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 RequestId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	EMMOClientFriendRequestDirection Direction = EMMOClientFriendRequestDirection::Incoming;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 OtherCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	FString OtherDisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 ExpiresAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientFriendListState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 OwnerCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	TArray<FMMOClientFriendEntry> Friends;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	TArray<int64> BlockedCharacterIds;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	TArray<FMMOClientFriendRequest> PendingRequests;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientPartyActionIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	EMMOClientPartyAction Action = EMMOClientPartyAction::Invite;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 TargetCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 InviteId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	EMMOClientPartyLootRule LootRule = EMMOClientPartyLootRule::Personal;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Party")
	int64 LootMasterCharacterId = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientFriendActionIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	EMMOClientFriendAction Action = EMMOClientFriendAction::Add;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 TargetCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Social")
	int64 RequestId = 0;
};
