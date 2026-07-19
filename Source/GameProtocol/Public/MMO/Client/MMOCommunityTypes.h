#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOSocialTypes.h"
#include "MMOCommunityTypes.generated.h"

UENUM(BlueprintType)
enum class EMMOClientChatChannelKind : uint8
{
	System = 0,
	Say = 1,
	Yell = 2,
	Whisper = 3,
	Party = 4,
	Raid = 5,
	Guild = 6,
	Officer = 7,
	Zone = 8,
	World = 9,
	Combat = 10
};

UENUM(BlueprintType)
enum class EMMOClientChatMessageKind : uint8
{
	Text = 0,
	Emote = 1,
	System = 2,
	Error = 3,
	Loot = 4
};

UENUM(BlueprintType)
enum class EMMOClientChatAction : uint8
{
	Send = 0,
	JoinChannel = 1,
	LeaveChannel = 2
};

UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EMMOClientGuildPermission : uint8
{
	None = 0,
	GuildChat = 1 << 0,
	Invite = 1 << 1,
	RemoveMember = 1 << 2,
	PromoteDemote = 1 << 3,
	ManageMotd = 1 << 4,
	ManageRanks = 1 << 5,
	OfficerChat = 1 << 6,
	GuildBank = 1 << 7
};

UENUM(BlueprintType)
enum class EMMOClientGuildAction : uint8
{
	Invite = 0,
	AcceptInvite = 1,
	DeclineInvite = 2,
	Leave = 3,
	RemoveMember = 4,
	Promote = 5,
	Demote = 6,
	SetMotd = 7
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientChatChannelState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 ChannelId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	EMMOClientChatChannelKind Kind = EMMOClientChatChannelKind::System;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	bool bJoined = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int32 UnreadCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 LastMessageSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientChatChannelListState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 OwnerCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	TArray<FMMOClientChatChannelState> Channels;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientChatMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 MessageId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 ChannelId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	EMMOClientChatChannelKind ChannelKind = EMMOClientChatChannelKind::System;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	EMMOClientChatMessageKind MessageKind = EMMOClientChatMessageKind::Text;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 SenderCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 SenderEntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	FString SenderDisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 RecipientCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	FString Text;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 SentAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 ServerSequence = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientGuildRank
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int32 RankId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int32 SortOrder = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild", meta = (Bitmask, BitmaskEnum = "/Script/GameProtocol.EMMOClientGuildPermission"))
	int32 Permissions = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientGuildMember
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 ClassId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int32 RankId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	EMMOClientSocialPresence Presence = EMMOClientSocialPresence::Offline;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 MapId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 ZoneId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 JoinedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 LastOnlineAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 Contribution = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientGuildState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 GuildId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	FString Tag;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 LeaderCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	FString MessageOfTheDay;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int32 MaximumMembers = 100;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	TArray<FMMOClientGuildRank> Ranks;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	TArray<FMMOClientGuildMember> Members;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientGuildInvite
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 InviteId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 GuildId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	FString GuildName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 InviterCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	FString InviterName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 InviteeCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 ExpiresAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientChatIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	EMMOClientChatAction Action = EMMOClientChatAction::Send;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 ChannelId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	EMMOClientChatChannelKind ChannelKind = EMMOClientChatChannelKind::Say;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	int64 RecipientCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Chat")
	FString Text;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientGuildActionIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	EMMOClientGuildAction Action = EMMOClientGuildAction::Invite;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 TargetCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	int64 InviteId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Guild")
	FString Text;
};
