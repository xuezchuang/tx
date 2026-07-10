#include "MMO/MMOClientSocialStateSubsystem.h"

namespace
{
	bool IsValidDisplayName(const FString& Value)
	{
		return !Value.TrimStartAndEnd().IsEmpty() && Value.Len() <= 64;
	}

	bool ValidateParty(const FMMOClientPartyState& Party, FString& OutError)
	{
		if (Party.PartyId <= 0 || Party.LeaderCharacterId <= 0 || Party.Revision <= 0
			|| Party.MaximumMembers < 2 || Party.MaximumMembers > 40
			|| Party.Members.IsEmpty() || Party.Members.Num() > Party.MaximumMembers
			|| static_cast<uint8>(Party.LootRule)
				> static_cast<uint8>(EMMOClientPartyLootRule::NeedBeforeGreed))
		{
			OutError = TEXT("party_identity_or_limits_invalid");
			return false;
		}
		TSet<int64> CharacterIds;
		TSet<int64> EntityIds;
		int32 LeaderCount = 0;
		for (const FMMOClientPartyMember& Member : Party.Members)
		{
			if (Member.CharacterId <= 0 || Member.EntityId < 0 || Member.Level <= 0
				|| Member.Revision <= 0 || !IsValidDisplayName(Member.DisplayName)
				|| !FMath::IsFinite(Member.HealthFraction)
				|| !FMath::IsFinite(Member.PrimaryResourceFraction)
				|| Member.HealthFraction < 0.0f || Member.HealthFraction > 1.0f
				|| Member.PrimaryResourceFraction < 0.0f
				|| Member.PrimaryResourceFraction > 1.0f
				|| static_cast<uint8>(Member.Role)
					> static_cast<uint8>(EMMOClientPartyMemberRole::Leader)
				|| static_cast<uint8>(Member.Presence)
					> static_cast<uint8>(EMMOClientPartyMemberPresence::Disconnected)
				|| CharacterIds.Contains(Member.CharacterId)
				|| (Member.EntityId > 0 && EntityIds.Contains(Member.EntityId)))
			{
				OutError = TEXT("party_member_invalid");
				return false;
			}
			CharacterIds.Add(Member.CharacterId);
			if (Member.EntityId > 0) EntityIds.Add(Member.EntityId);
			if (Member.Role == EMMOClientPartyMemberRole::Leader)
			{
				++LeaderCount;
				if (Member.CharacterId != Party.LeaderCharacterId)
				{
					OutError = TEXT("party_leader_role_mismatch");
					return false;
				}
			}
		}
		if (LeaderCount != 1 || !CharacterIds.Contains(Party.LeaderCharacterId))
		{
			OutError = TEXT("party_leader_missing_or_duplicated");
			return false;
		}
		if (Party.LootRule == EMMOClientPartyLootRule::MasterLoot
			&& !CharacterIds.Contains(Party.LootMasterCharacterId))
		{
			OutError = TEXT("party_loot_master_invalid");
			return false;
		}
		return true;
	}

	bool ValidateInvites(const TArray<FMMOClientPartyInvite>& Invites, FString& OutError)
	{
		TSet<int64> InviteIds;
		for (const FMMOClientPartyInvite& Invite : Invites)
		{
			if (Invite.InviteId <= 0 || Invite.InviterCharacterId <= 0
				|| Invite.InviteeCharacterId <= 0 || Invite.CreatedAtMs < 0
				|| Invite.ExpiresAtMs <= Invite.CreatedAtMs
				|| !IsValidDisplayName(Invite.InviterName)
				|| InviteIds.Contains(Invite.InviteId))
			{
				OutError = TEXT("party_invite_invalid");
				return false;
			}
			InviteIds.Add(Invite.InviteId);
		}
		return true;
	}

	bool ValidateFriendList(const FMMOClientFriendListState& List, FString& OutError)
	{
		if (List.OwnerCharacterId <= 0 || List.Revision <= 0)
		{
			OutError = TEXT("friend_list_identity_or_revision_invalid");
			return false;
		}
		TSet<int64> FriendIds;
		for (const FMMOClientFriendEntry& Friend : List.Friends)
		{
			if (Friend.CharacterId <= 0 || Friend.CharacterId == List.OwnerCharacterId
				|| Friend.Level <= 0 || Friend.LastOnlineAtMs < 0 || Friend.Revision <= 0
				|| !IsValidDisplayName(Friend.DisplayName) || Friend.Note.Len() > 256
				|| static_cast<uint8>(Friend.Presence)
					> static_cast<uint8>(EMMOClientSocialPresence::Busy)
				|| FriendIds.Contains(Friend.CharacterId))
			{
				OutError = TEXT("friend_entry_invalid");
				return false;
			}
			FriendIds.Add(Friend.CharacterId);
		}
		TSet<int64> BlockedIds;
		for (const int64 CharacterId : List.BlockedCharacterIds)
		{
			if (CharacterId <= 0 || CharacterId == List.OwnerCharacterId
				|| FriendIds.Contains(CharacterId) || BlockedIds.Contains(CharacterId))
			{
				OutError = TEXT("blocked_character_invalid");
				return false;
			}
			BlockedIds.Add(CharacterId);
		}
		TSet<int64> RequestIds;
		for (const FMMOClientFriendRequest& Request : List.PendingRequests)
		{
			if (Request.RequestId <= 0 || Request.OtherCharacterId <= 0
				|| Request.OtherCharacterId == List.OwnerCharacterId
				|| Request.CreatedAtMs < 0 || Request.ExpiresAtMs <= Request.CreatedAtMs
				|| !IsValidDisplayName(Request.OtherDisplayName)
				|| static_cast<uint8>(Request.Direction)
					> static_cast<uint8>(EMMOClientFriendRequestDirection::Outgoing)
				|| FriendIds.Contains(Request.OtherCharacterId)
				|| BlockedIds.Contains(Request.OtherCharacterId)
				|| RequestIds.Contains(Request.RequestId))
			{
				OutError = TEXT("friend_request_invalid");
				return false;
			}
			RequestIds.Add(Request.RequestId);
		}
		return true;
	}
}

void UMMOClientSocialStateSubsystem::Deinitialize()
{
	ClearAuthoritativeSocialState();
	Super::Deinitialize();
}

bool UMMOClientSocialStateSubsystem::ApplyPartySnapshot(
	const FMMOClientPartyState& Snapshot, FString& OutError)
{
	if (!ValidateParty(Snapshot, OutError)) return false;
	if (Party.PartyId != 0 && Party.PartyId != Snapshot.PartyId)
	{
		OutError = TEXT("party_identity_conflict");
		return false;
	}
	if (Party.Revision != 0 && Snapshot.Revision < Party.Revision)
	{
		OutError = TEXT("party_revision_regressed");
		return false;
	}
	Party = Snapshot;
	OnPartyStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOClientSocialStateSubsystem::ApplyPartyInvites(
	const TArray<FMMOClientPartyInvite>& Invites, FString& OutError)
{
	if (!ValidateInvites(Invites, OutError)) return false;
	PartyInvites = Invites;
	OnPartyStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOClientSocialStateSubsystem::ApplyFriendListSnapshot(
	const FMMOClientFriendListState& Snapshot, FString& OutError)
{
	if (!ValidateFriendList(Snapshot, OutError)) return false;
	if (FriendList.OwnerCharacterId != 0
		&& FriendList.OwnerCharacterId != Snapshot.OwnerCharacterId)
	{
		OutError = TEXT("friend_list_owner_conflict");
		return false;
	}
	if (FriendList.Revision != 0 && Snapshot.Revision < FriendList.Revision)
	{
		OutError = TEXT("friend_list_revision_regressed");
		return false;
	}
	FriendList = Snapshot;
	OnFriendListChanged.Broadcast();
	OutError.Reset();
	return true;
}

void UMMOClientSocialStateSubsystem::ClearPartyState()
{
	const bool bHadState = Party.PartyId > 0 || !PartyInvites.IsEmpty();
	Party = FMMOClientPartyState{};
	PartyInvites.Reset();
	if (bHadState) OnPartyStateChanged.Broadcast();
}

void UMMOClientSocialStateSubsystem::ClearAuthoritativeSocialState()
{
	const bool bHadFriends = FriendList.OwnerCharacterId > 0;
	ClearPartyState();
	FriendList = FMMOClientFriendListState{};
	if (bHadFriends) OnFriendListChanged.Broadcast();
}

bool UMMOClientSocialStateSubsystem::FindPartyMember(
	const int64 CharacterId, FMMOClientPartyMember& OutMember) const
{
	OutMember = FMMOClientPartyMember{};
	if (const FMMOClientPartyMember* Member = Party.Members.FindByPredicate(
		[CharacterId](const FMMOClientPartyMember& Value)
		{
			return Value.CharacterId == CharacterId;
		}))
	{
		OutMember = *Member;
		return true;
	}
	return false;
}

bool UMMOClientSocialStateSubsystem::FindFriend(
	const int64 CharacterId, FMMOClientFriendEntry& OutFriend) const
{
	OutFriend = FMMOClientFriendEntry{};
	if (const FMMOClientFriendEntry* Friend = FriendList.Friends.FindByPredicate(
		[CharacterId](const FMMOClientFriendEntry& Value)
		{
			return Value.CharacterId == CharacterId;
		}))
	{
		OutFriend = *Friend;
		return true;
	}
	return false;
}

bool UMMOClientSocialStateSubsystem::IsCharacterBlocked(const int64 CharacterId) const
{
	return FriendList.BlockedCharacterIds.Contains(CharacterId);
}
