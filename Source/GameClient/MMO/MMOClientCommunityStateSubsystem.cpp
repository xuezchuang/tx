#include "MMO/MMOClientCommunityStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientSocialStateSubsystem.h"

#include "Algo/Reverse.h"

namespace
{
	bool IsValidName(const FString& Value, const int32 MaximumLength)
	{
		return !Value.TrimStartAndEnd().IsEmpty() && Value.Len() <= MaximumLength;
	}

	bool ContainsEmbeddedNull(const FString& Value)
	{
		for (int32 Index = 0; Index < Value.Len(); ++Index)
		{
			if (Value[Index] == TEXT('\0')) return true;
		}
		return false;
	}

	bool ValidateChannels(const FMMOClientChatChannelListState& State, FString& OutError)
	{
		if (State.OwnerCharacterId <= 0 || State.Revision <= 0)
		{
			OutError = TEXT("chat_channel_list_identity_or_revision_invalid");
			return false;
		}
		TSet<int64> ChannelIds;
		for (const FMMOClientChatChannelState& Channel : State.Channels)
		{
			if (Channel.ChannelId <= 0 || Channel.Revision <= 0 || Channel.UnreadCount < 0
				|| Channel.LastMessageSequence < 0 || !IsValidName(Channel.DisplayName, 64)
				|| static_cast<uint8>(Channel.Kind)
					> static_cast<uint8>(EMMOClientChatChannelKind::Combat)
				|| ChannelIds.Contains(Channel.ChannelId))
			{
				OutError = TEXT("chat_channel_invalid");
				return false;
			}
			ChannelIds.Add(Channel.ChannelId);
		}
		return true;
	}

	bool ValidateMessage(const FMMOClientChatMessage& Message, FString& OutError)
	{
		if (Message.MessageId <= 0 || Message.ChannelId <= 0
			|| Message.ServerSequence <= 0 || Message.SentAtMs < 0
			|| Message.Text.TrimStartAndEnd().IsEmpty() || Message.Text.Len() > 512
			|| ContainsEmbeddedNull(Message.Text)
			|| static_cast<uint8>(Message.ChannelKind)
				> static_cast<uint8>(EMMOClientChatChannelKind::Combat)
			|| static_cast<uint8>(Message.MessageKind)
				> static_cast<uint8>(EMMOClientChatMessageKind::Loot))
		{
			OutError = TEXT("chat_message_invalid");
			return false;
		}
		const bool bSystemMessage = Message.MessageKind == EMMOClientChatMessageKind::System
			|| Message.MessageKind == EMMOClientChatMessageKind::Error;
		if (!bSystemMessage && (Message.SenderCharacterId <= 0
			|| !IsValidName(Message.SenderDisplayName, 64)))
		{
			OutError = TEXT("chat_sender_invalid");
			return false;
		}
		if (Message.ChannelKind == EMMOClientChatChannelKind::Whisper
			&& Message.RecipientCharacterId <= 0)
		{
			OutError = TEXT("chat_whisper_recipient_invalid");
			return false;
		}
		return true;
	}

	bool ValidateGuild(const FMMOClientGuildState& Guild, FString& OutError)
	{
		if (Guild.GuildId <= 0 || Guild.LeaderCharacterId <= 0 || Guild.Level <= 0
			|| Guild.Revision <= 0 || Guild.CreatedAtMs < 0
			|| Guild.MaximumMembers < 1 || Guild.MaximumMembers > 1000
			|| Guild.Members.IsEmpty() || Guild.Members.Num() > Guild.MaximumMembers
			|| !IsValidName(Guild.Name, 64) || Guild.Tag.Len() > 12
			|| Guild.MessageOfTheDay.Len() > 512 || Guild.Ranks.IsEmpty())
		{
			OutError = TEXT("guild_identity_or_limits_invalid");
			return false;
		}
		TSet<int32> RankIds;
		TSet<int32> SortOrders;
		for (const FMMOClientGuildRank& Rank : Guild.Ranks)
		{
			if (Rank.RankId <= 0 || Rank.SortOrder < 0 || !IsValidName(Rank.DisplayName, 48)
				|| (Rank.Permissions & ~0xff) != 0 || RankIds.Contains(Rank.RankId)
				|| SortOrders.Contains(Rank.SortOrder))
			{
				OutError = TEXT("guild_rank_invalid");
				return false;
			}
			RankIds.Add(Rank.RankId);
			SortOrders.Add(Rank.SortOrder);
		}
		TSet<int64> CharacterIds;
		TSet<int64> EntityIds;
		bool bLeaderFound = false;
		for (const FMMOClientGuildMember& Member : Guild.Members)
		{
			if (Member.CharacterId <= 0 || Member.EntityId < 0 || Member.Level <= 0
				|| Member.RankId <= 0 || Member.JoinedAtMs < 0 || Member.LastOnlineAtMs < 0
				|| Member.Contribution < 0 || Member.Revision <= 0
				|| !IsValidName(Member.DisplayName, 64) || !RankIds.Contains(Member.RankId)
				|| static_cast<uint8>(Member.Presence)
					> static_cast<uint8>(EMMOClientSocialPresence::Busy)
				|| CharacterIds.Contains(Member.CharacterId)
				|| (Member.EntityId > 0 && EntityIds.Contains(Member.EntityId)))
			{
				OutError = TEXT("guild_member_invalid");
				return false;
			}
			CharacterIds.Add(Member.CharacterId);
			if (Member.EntityId > 0) EntityIds.Add(Member.EntityId);
			if (Member.CharacterId == Guild.LeaderCharacterId) bLeaderFound = true;
		}
		if (!bLeaderFound)
		{
			OutError = TEXT("guild_leader_missing");
			return false;
		}
		return true;
	}

	bool ValidateGuildInvites(const TArray<FMMOClientGuildInvite>& Invites, FString& OutError)
	{
		TSet<int64> InviteIds;
		for (const FMMOClientGuildInvite& Invite : Invites)
		{
			if (Invite.InviteId <= 0 || Invite.GuildId <= 0
				|| Invite.InviterCharacterId <= 0 || Invite.InviteeCharacterId <= 0
				|| Invite.CreatedAtMs < 0 || Invite.ExpiresAtMs <= Invite.CreatedAtMs
				|| !IsValidName(Invite.GuildName, 64) || !IsValidName(Invite.InviterName, 64)
				|| InviteIds.Contains(Invite.InviteId))
			{
				OutError = TEXT("guild_invite_invalid");
				return false;
			}
			InviteIds.Add(Invite.InviteId);
		}
		return true;
	}
}

void UMMOClientCommunityStateSubsystem::Deinitialize()
{
	ClearAuthoritativeCommunityState();
	Super::Deinitialize();
}

bool UMMOClientCommunityStateSubsystem::ApplyChatChannelSnapshot(
	const FMMOClientChatChannelListState& Snapshot, FString& OutError)
{
	if (!ValidateChannels(Snapshot, OutError)) return false;
	if (ChatChannels.OwnerCharacterId != 0
		&& ChatChannels.OwnerCharacterId != Snapshot.OwnerCharacterId)
	{
		OutError = TEXT("chat_channel_owner_conflict");
		return false;
	}
	if (ChatChannels.Revision != 0 && Snapshot.Revision < ChatChannels.Revision)
	{
		OutError = TEXT("chat_channel_revision_regressed");
		return false;
	}
	ChatChannels = Snapshot;
	ChatMessages.RemoveAll([&Snapshot](const FMMOClientChatMessage& Message)
	{
		return !Snapshot.Channels.ContainsByPredicate(
			[&Message](const FMMOClientChatChannelState& Channel)
			{
				return Channel.ChannelId == Message.ChannelId;
			});
	});
	ChatMessageIds.Reset();
	for (const FMMOClientChatMessage& Message : ChatMessages) ChatMessageIds.Add(Message.MessageId);
	if (ActiveChatChannelId != 0 && !Snapshot.Channels.ContainsByPredicate(
		[this](const FMMOClientChatChannelState& Channel)
		{
			return Channel.ChannelId == ActiveChatChannelId;
		})) ActiveChatChannelId = 0;
	OnChatStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOClientCommunityStateSubsystem::ApplyChatMessage(
	const FMMOClientChatMessage& Message, FString& OutError)
{
	if (!ValidateMessage(Message, OutError)) return false;
	FMMOClientChatChannelState* Channel = ChatChannels.Channels.FindByPredicate(
		[&Message](const FMMOClientChatChannelState& Value)
		{
			return Value.ChannelId == Message.ChannelId;
		});
	if (!Channel || Channel->Kind != Message.ChannelKind)
	{
		OutError = TEXT("chat_message_channel_mismatch");
		return false;
	}
	if (ChatMessageIds.Contains(Message.MessageId)
		|| Message.ServerSequence <= Channel->LastMessageSequence)
	{
		OutError = TEXT("chat_message_duplicate_or_out_of_order");
		return false;
	}
	Channel->LastMessageSequence = Message.ServerSequence;
	const UMMOClientSocialStateSubsystem* SocialState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientSocialStateSubsystem>() : nullptr;
	if (Message.SenderCharacterId > 0 && SocialState
		&& SocialState->IsCharacterBlocked(Message.SenderCharacterId))
	{
		OnChatStateChanged.Broadcast();
		OutError.Reset();
		return true;
	}
	ChatMessages.Add(Message);
	ChatMessageIds.Add(Message.MessageId);
	if (ActiveChatChannelId != Message.ChannelId)
		Channel->UnreadCount = FMath::Min(MAX_int32, Channel->UnreadCount + 1);
	TrimChatHistory(Message.ChannelId);
	OnChatStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOClientCommunityStateSubsystem::ApplyGuildSnapshot(
	const FMMOClientGuildState& Snapshot, FString& OutError)
{
	if (!ValidateGuild(Snapshot, OutError)) return false;
	if (Guild.GuildId != 0 && Guild.GuildId != Snapshot.GuildId)
	{
		OutError = TEXT("guild_identity_conflict");
		return false;
	}
	if (Guild.Revision != 0 && Snapshot.Revision < Guild.Revision)
	{
		OutError = TEXT("guild_revision_regressed");
		return false;
	}
	Guild = Snapshot;
	OnGuildStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOClientCommunityStateSubsystem::ApplyGuildInvites(
	const TArray<FMMOClientGuildInvite>& Invites, FString& OutError)
{
	if (!ValidateGuildInvites(Invites, OutError)) return false;
	GuildInvites = Invites;
	OnGuildStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

void UMMOClientCommunityStateSubsystem::ClearGuildState()
{
	const bool bHadState = Guild.GuildId > 0 || !GuildInvites.IsEmpty();
	Guild = FMMOClientGuildState{};
	GuildInvites.Reset();
	if (bHadState) OnGuildStateChanged.Broadcast();
}

void UMMOClientCommunityStateSubsystem::ClearAuthoritativeCommunityState()
{
	const bool bHadChat = ChatChannels.OwnerCharacterId > 0 || !ChatMessages.IsEmpty();
	ChatChannels = FMMOClientChatChannelListState{};
	ChatMessages.Reset();
	ChatMessageIds.Reset();
	ActiveChatChannelId = 0;
	if (bHadChat) OnChatStateChanged.Broadcast();
	ClearGuildState();
}

bool UMMOClientCommunityStateSubsystem::SetActiveChatChannel(const int64 ChannelId)
{
	if (!ChatChannels.Channels.ContainsByPredicate([ChannelId](const FMMOClientChatChannelState& Channel)
	{
		return Channel.ChannelId == ChannelId && Channel.bJoined;
	})) return false;
	ActiveChatChannelId = ChannelId;
	return MarkChatChannelRead(ChannelId);
}

bool UMMOClientCommunityStateSubsystem::MarkChatChannelRead(const int64 ChannelId)
{
	FMMOClientChatChannelState* Channel = ChatChannels.Channels.FindByPredicate(
		[ChannelId](const FMMOClientChatChannelState& Value)
		{
			return Value.ChannelId == ChannelId;
		});
	if (!Channel) return false;
	Channel->UnreadCount = 0;
	OnChatStateChanged.Broadcast();
	return true;
}

TArray<FMMOClientChatMessage> UMMOClientCommunityStateSubsystem::GetChatMessages(
	const int64 ChannelId, const int32 MaximumEntries) const
{
	TArray<FMMOClientChatMessage> Result;
	if (MaximumEntries <= 0) return Result;
	const int32 Limit = FMath::Clamp(MaximumEntries, 1, MaximumMessagesPerChannel);
	for (int32 Index = ChatMessages.Num() - 1; Index >= 0 && Result.Num() < Limit; --Index)
	{
		if (ChatMessages[Index].ChannelId == ChannelId) Result.Add(ChatMessages[Index]);
	}
	Algo::Reverse(Result);
	return Result;
}

bool UMMOClientCommunityStateSubsystem::FindGuildMember(
	const int64 CharacterId, FMMOClientGuildMember& OutMember) const
{
	OutMember = FMMOClientGuildMember{};
	if (const FMMOClientGuildMember* Member = Guild.Members.FindByPredicate(
		[CharacterId](const FMMOClientGuildMember& Value) { return Value.CharacterId == CharacterId; }))
	{
		OutMember = *Member;
		return true;
	}
	return false;
}

bool UMMOClientCommunityStateSubsystem::FindGuildRank(
	const int32 RankId, FMMOClientGuildRank& OutRank) const
{
	OutRank = FMMOClientGuildRank{};
	if (const FMMOClientGuildRank* Rank = Guild.Ranks.FindByPredicate(
		[RankId](const FMMOClientGuildRank& Value) { return Value.RankId == RankId; }))
	{
		OutRank = *Rank;
		return true;
	}
	return false;
}

bool UMMOClientCommunityStateSubsystem::HasGuildPermission(
	const int64 CharacterId, const EMMOClientGuildPermission Permission) const
{
	FMMOClientGuildMember Member;
	FMMOClientGuildRank Rank;
	return FindGuildMember(CharacterId, Member) && FindGuildRank(Member.RankId, Rank)
		&& (Rank.Permissions & static_cast<int32>(Permission)) != 0;
}

void UMMOClientCommunityStateSubsystem::TrimChatHistory(const int64 ChannelId)
{
	int32 ChannelCount = 0;
	for (const FMMOClientChatMessage& Message : ChatMessages)
		if (Message.ChannelId == ChannelId) ++ChannelCount;
	while (ChannelCount > MaximumMessagesPerChannel)
	{
		const int32 Index = ChatMessages.IndexOfByPredicate(
			[ChannelId](const FMMOClientChatMessage& Message)
			{
				return Message.ChannelId == ChannelId;
			});
		if (Index == INDEX_NONE) break;
		ChatMessageIds.Remove(ChatMessages[Index].MessageId);
		ChatMessages.RemoveAt(Index, 1, EAllowShrinking::No);
		--ChannelCount;
	}
	while (ChatMessages.Num() > MaximumTotalMessages)
	{
		ChatMessageIds.Remove(ChatMessages[0].MessageId);
		ChatMessages.RemoveAt(0, 1, EAllowShrinking::No);
	}
}
