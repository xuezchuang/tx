#include "MMO/MMOClientIntentSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientCommunityStateSubsystem.h"
#include "MMO/MMOClientEconomyStateSubsystem.h"
#include "MMO/MMOClientSocialStateSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "MMO/Runtime/MMOClientCommandSubsystem.h"
#include "Misc/Crc.h"
#include "StructUtils/InstancedStruct.h"

namespace
{
	constexpr int32 MaximumClaimEntriesPerRequest = 128;
	constexpr int32 MaximumTransactionQuantity = 1'000'000;
}

void UMMOClientIntentSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UMMOClientCommandSubsystem>();
	CommandSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientCommandSubsystem>()
		: nullptr;
}

void UMMOClientIntentSubsystem::Deinitialize()
{
	CommandSubsystem.Reset();
	LastAcceptedOperationId = 0;
	Super::Deinitialize();
}

bool UMMOClientIntentSubsystem::RequestNpcInteraction(
	const int64 NpcEntityId, FString& OutError)
{
	int64 CharacterId = 0;
	if (!ResolveAuthoritativeCharacter(CharacterId, OutError)
		|| !ValidateNpc(NpcEntityId, OutError)) return false;
	FMMOClientNpcInteractionIntent Intent;
	Intent.NpcEntityId = NpcEntityId;
	if (!SubmitIntent(FMMOClientFeatureIds::World, FMMOClientCommandNames::InteractNpc,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnNpcInteractionRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestOpenLoot(
	const int64 LootInstanceId, const int64 ServerNowMs, FString& OutError)
{
	int64 CharacterId = 0;
	if (!ResolveAuthoritativeCharacter(CharacterId, OutError)) return false;
	const UMMOWorldInteractionStateSubsystem* WorldState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOWorldInteractionStateSubsystem>() : nullptr;
	FMMOClientLootInstance Loot;
	if (!WorldState || !WorldState->FindLoot(LootInstanceId, Loot))
	{
		OutError = TEXT("loot_not_found");
		return false;
	}
	if (WorldState->IsLootExpired(LootInstanceId, ServerNowMs))
	{
		OutError = TEXT("loot_expired");
		return false;
	}
	if (!Loot.EligibleCharacterIds.IsEmpty()
		&& !Loot.EligibleCharacterIds.Contains(CharacterId))
	{
		OutError = TEXT("character_not_eligible_for_loot");
		return false;
	}
	FMMOClientOpenLootIntent Intent;
	Intent.LootInstanceId = LootInstanceId;
	if (!SubmitIntent(FMMOClientFeatureIds::World, FMMOClientCommandNames::OpenLoot,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnOpenLootRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestClaimLoot(
	const int64 LootInstanceId, const TArray<int32>& EntryInstanceIds,
	const int64 ServerNowMs, FString& OutError)
{
	int64 CharacterId = 0;
	if (!ResolveAuthoritativeCharacter(CharacterId, OutError)) return false;
	if (EntryInstanceIds.IsEmpty() || EntryInstanceIds.Num() > MaximumClaimEntriesPerRequest)
	{
		OutError = TEXT("loot_claim_entry_count_invalid");
		return false;
	}
	const UMMOWorldInteractionStateSubsystem* WorldState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOWorldInteractionStateSubsystem>() : nullptr;
	if (!WorldState)
	{
		OutError = TEXT("world_state_unavailable");
		return false;
	}
	TSet<int32> ClaimableIds;
	for (const FMMOClientLootItem& Item :
		WorldState->GetClaimableLootItems(LootInstanceId, CharacterId, ServerNowMs))
	{
		ClaimableIds.Add(Item.EntryInstanceId);
	}
	for (const FMMOClientLootCurrency& Currency :
		WorldState->GetClaimableLootCurrencies(LootInstanceId, CharacterId, ServerNowMs))
	{
		ClaimableIds.Add(Currency.EntryInstanceId);
	}
	TSet<int32> RequestedIds;
	for (const int32 EntryId : EntryInstanceIds)
	{
		if (EntryId <= 0 || RequestedIds.Contains(EntryId) || !ClaimableIds.Contains(EntryId))
		{
			OutError = TEXT("loot_claim_entry_invalid");
			return false;
		}
		RequestedIds.Add(EntryId);
	}
	FMMOClientClaimLootIntent Intent;
	Intent.LootInstanceId = LootInstanceId;
	Intent.EntryInstanceIds = EntryInstanceIds;
	if (!SubmitIntent(FMMOClientFeatureIds::World, FMMOClientCommandNames::ClaimLoot,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnClaimLootRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestOpenShop(
	const int64 NpcEntityId, FString& OutError)
{
	int64 CharacterId = 0;
	if (!ResolveAuthoritativeCharacter(CharacterId, OutError)
		|| !ValidateNpc(NpcEntityId, OutError)) return false;
	FMMOClientOpenShopIntent Intent;
	Intent.NpcEntityId = NpcEntityId;
	if (!SubmitIntent(FMMOClientFeatureIds::World, FMMOClientCommandNames::OpenShop,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnOpenShopRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestBuyShopOffer(
	const int64 NpcEntityId, const int64 ShopId, const int64 OfferId,
	const int32 Quantity, FString& OutError)
{
	int64 CharacterId = 0;
	if (!ResolveAuthoritativeCharacter(CharacterId, OutError)
		|| !ValidateNpc(NpcEntityId, OutError)) return false;
	if (ShopId <= 0 || OfferId <= 0 || Quantity <= 0
		|| Quantity > MaximumTransactionQuantity)
	{
		OutError = TEXT("shop_purchase_parameters_invalid");
		return false;
	}
	const UMMOWorldInteractionStateSubsystem* WorldState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOWorldInteractionStateSubsystem>() : nullptr;
	FMMOClientShopState Shop;
	if (!WorldState || !WorldState->FindShop(ShopId, Shop))
	{
		OutError = TEXT("shop_not_found");
		return false;
	}
	const FMMOClientShopOfferState* Offer = Shop.Offers.FindByPredicate(
		[OfferId](const FMMOClientShopOfferState& Value) { return Value.OfferId == OfferId; });
	if (!Offer)
	{
		OutError = TEXT("shop_offer_not_found");
		return false;
	}
	// Zero stock can represent an unlimited offer in legacy data, so only a
	// positive authoritative stock value is used for client-side preflight.
	if (Offer->RemainingStock > 0 && Quantity > Offer->RemainingStock)
	{
		OutError = TEXT("shop_offer_stock_insufficient");
		return false;
	}
	FMMOClientBuyShopOfferIntent Intent;
	Intent.NpcEntityId = NpcEntityId;
	Intent.ShopId = ShopId;
	Intent.OfferId = OfferId;
	Intent.Quantity = Quantity;
	if (!SubmitIntent(FMMOClientFeatureIds::Economy, FMMOClientCommandNames::BuyShopOffer,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnBuyShopOfferRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestSellItem(
	const int64 NpcEntityId, const int64 ItemInstanceId,
	const int32 Quantity, FString& OutError)
{
	int64 CharacterId = 0;
	if (!ResolveAuthoritativeCharacter(CharacterId, OutError)
		|| !ValidateNpc(NpcEntityId, OutError)) return false;
	if (ItemInstanceId <= 0 || Quantity <= 0 || Quantity > MaximumTransactionQuantity)
	{
		OutError = TEXT("sell_item_parameters_invalid");
		return false;
	}
	const UMMOClientStateSubsystem* ClientState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
	FMMOClientItemInstance Item;
	if (!ClientState || !ClientState->FindItemInstance(ItemInstanceId, Item))
	{
		OutError = TEXT("sell_item_not_found");
		return false;
	}
	if (Quantity > Item.Quantity)
	{
		OutError = TEXT("sell_item_quantity_exceeds_stack");
		return false;
	}
	FMMOClientSellItemIntent Intent;
	Intent.NpcEntityId = NpcEntityId;
	Intent.ItemInstanceId = ItemInstanceId;
	Intent.Quantity = Quantity;
	if (!SubmitIntent(FMMOClientFeatureIds::Economy, FMMOClientCommandNames::SellItem,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnSellItemRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestQuestMutation(
	const int64 QuestId, const EMMOClientQuestMutationAction Action,
	const int64 NpcEntityId, FString& OutError)
{
	int64 CharacterId = 0;
	if (!ResolveAuthoritativeCharacter(CharacterId, OutError)) return false;
	if (QuestId <= 0 || static_cast<uint8>(Action)
		> static_cast<uint8>(EMMOClientQuestMutationAction::Abandon))
	{
		OutError = TEXT("quest_mutation_parameters_invalid");
		return false;
	}
	if (NpcEntityId > 0 && !ValidateNpc(NpcEntityId, OutError)) return false;
	if ((Action == EMMOClientQuestMutationAction::Accept
		|| Action == EMMOClientQuestMutationAction::TurnIn) && NpcEntityId <= 0)
	{
		OutError = TEXT("quest_mutation_requires_npc");
		return false;
	}
	FMMOClientQuestMutationIntent Intent;
	Intent.QuestId = QuestId;
	Intent.Action = Action;
	Intent.NpcEntityId = NpcEntityId;
	if (!SubmitIntent(FMMOClientFeatureIds::Gameplay, FMMOClientCommandNames::MutateQuest,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnQuestMutationRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestPartyAction(
	const EMMOClientPartyAction Action, const int64 TargetCharacterId,
	const int64 InviteId, const EMMOClientPartyLootRule LootRule,
	const int64 LootMasterCharacterId, FString& OutError)
{
	int64 LocalCharacterId = 0;
	if (!ResolveAuthoritativeCharacter(LocalCharacterId, OutError)) return false;
	if (static_cast<uint8>(Action) > static_cast<uint8>(EMMOClientPartyAction::SetLootRule)
		|| static_cast<uint8>(LootRule)
			> static_cast<uint8>(EMMOClientPartyLootRule::NeedBeforeGreed))
	{
		OutError = TEXT("party_action_invalid");
		return false;
	}
	const UMMOClientSocialStateSubsystem* SocialState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientSocialStateSubsystem>() : nullptr;
	const bool bHasParty = SocialState && SocialState->HasParty();
	const FMMOClientPartyState Party = bHasParty
		? SocialState->GetParty() : FMMOClientPartyState{};
	FMMOClientPartyMember LocalMember;
	const bool bLocalMember = bHasParty
		&& SocialState->FindPartyMember(LocalCharacterId, LocalMember);
	const bool bLeader = bLocalMember
		&& LocalMember.Role == EMMOClientPartyMemberRole::Leader;
	const bool bCanInvite = !bHasParty || (bLocalMember
		&& (LocalMember.Role == EMMOClientPartyMemberRole::Leader
			|| LocalMember.Role == EMMOClientPartyMemberRole::Assistant));

	switch (Action)
	{
	case EMMOClientPartyAction::Invite:
		if (TargetCharacterId <= 0 || TargetCharacterId == LocalCharacterId || !bCanInvite)
		{
			OutError = TEXT("party_invite_not_allowed");
			return false;
		}
		break;
	case EMMOClientPartyAction::AcceptInvite:
	case EMMOClientPartyAction::DeclineInvite:
		if ((Action == EMMOClientPartyAction::AcceptInvite && bHasParty)
			|| InviteId <= 0 || !SocialState
			|| !SocialState->GetPartyInvites().ContainsByPredicate(
				[InviteId, LocalCharacterId](const FMMOClientPartyInvite& Invite)
				{
					return Invite.InviteId == InviteId
						&& Invite.InviteeCharacterId == LocalCharacterId;
				}))
		{
			OutError = bHasParty && Action == EMMOClientPartyAction::AcceptInvite
				? TEXT("already_in_party") : TEXT("party_invite_not_found");
			return false;
		}
		break;
	case EMMOClientPartyAction::Leave:
		if (!bLocalMember)
		{
			OutError = TEXT("party_membership_required");
			return false;
		}
		break;
	case EMMOClientPartyAction::Kick:
	case EMMOClientPartyAction::PromoteLeader:
	{
		FMMOClientPartyMember TargetMember;
		if (!bLeader || TargetCharacterId <= 0 || TargetCharacterId == LocalCharacterId
			|| !SocialState->FindPartyMember(TargetCharacterId, TargetMember)
			|| TargetMember.Role == EMMOClientPartyMemberRole::Leader)
		{
			OutError = TEXT("party_member_management_not_allowed");
			return false;
		}
		break;
	}
	case EMMOClientPartyAction::SetLootRule:
		if (!bLeader || (LootRule == EMMOClientPartyLootRule::MasterLoot
			&& (LootMasterCharacterId <= 0 || !Party.Members.ContainsByPredicate(
				[LootMasterCharacterId](const FMMOClientPartyMember& Member)
				{
					return Member.CharacterId == LootMasterCharacterId;
				}))))
		{
			OutError = TEXT("party_loot_rule_change_not_allowed");
			return false;
		}
		break;
	default:
		OutError = TEXT("party_action_invalid");
		return false;
	}

	FMMOClientPartyActionIntent Intent;
	Intent.Action = Action;
	Intent.TargetCharacterId = TargetCharacterId;
	Intent.InviteId = InviteId;
	Intent.LootRule = LootRule;
	Intent.LootMasterCharacterId = LootMasterCharacterId;
	if (!SubmitIntent(FMMOClientFeatureIds::Social, FMMOClientCommandNames::PartyAction,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnPartyActionRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestFriendAction(
	const EMMOClientFriendAction Action, const int64 TargetCharacterId,
	const int64 RequestId, FString& OutError)
{
	int64 LocalCharacterId = 0;
	if (!ResolveAuthoritativeCharacter(LocalCharacterId, OutError)) return false;
	if (static_cast<uint8>(Action) > static_cast<uint8>(EMMOClientFriendAction::DeclineRequest))
	{
		OutError = TEXT("friend_action_invalid");
		return false;
	}
	const UMMOClientSocialStateSubsystem* SocialState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientSocialStateSubsystem>() : nullptr;
	FMMOClientFriendEntry Friend;
	const bool bIsFriend = SocialState && SocialState->FindFriend(TargetCharacterId, Friend);
	const bool bIsBlocked = SocialState && SocialState->IsCharacterBlocked(TargetCharacterId);

	switch (Action)
	{
	case EMMOClientFriendAction::Add:
		if (TargetCharacterId <= 0 || TargetCharacterId == LocalCharacterId
			|| bIsFriend || bIsBlocked)
		{
			OutError = TEXT("friend_add_not_allowed");
			return false;
		}
		break;
	case EMMOClientFriendAction::Remove:
		if (!bIsFriend)
		{
			OutError = TEXT("friend_not_found");
			return false;
		}
		break;
	case EMMOClientFriendAction::Block:
		if (TargetCharacterId <= 0 || TargetCharacterId == LocalCharacterId || bIsBlocked)
		{
			OutError = TEXT("friend_block_not_allowed");
			return false;
		}
		break;
	case EMMOClientFriendAction::Unblock:
		if (!bIsBlocked)
		{
			OutError = TEXT("blocked_character_not_found");
			return false;
		}
		break;
	case EMMOClientFriendAction::AcceptRequest:
	case EMMOClientFriendAction::DeclineRequest:
		if (RequestId <= 0 || TargetCharacterId <= 0
			|| !SocialState || !SocialState->HasFriendList()
			|| !SocialState->GetFriendList().PendingRequests.ContainsByPredicate(
				[RequestId, TargetCharacterId](const FMMOClientFriendRequest& Request)
				{
					return Request.RequestId == RequestId
						&& Request.OtherCharacterId == TargetCharacterId
						&& Request.Direction == EMMOClientFriendRequestDirection::Incoming;
				}))
		{
			OutError = TEXT("incoming_friend_request_not_found");
			return false;
		}
		break;
	default:
		OutError = TEXT("friend_action_invalid");
		return false;
	}

	FMMOClientFriendActionIntent Intent;
	Intent.Action = Action;
	Intent.TargetCharacterId = TargetCharacterId;
	Intent.RequestId = RequestId;
	if (!SubmitIntent(FMMOClientFeatureIds::Social, FMMOClientCommandNames::FriendAction,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnFriendActionRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestChatAction(
	const EMMOClientChatAction Action, const int64 ChannelId,
	const EMMOClientChatChannelKind ChannelKind, const int64 RecipientCharacterId,
	const FString& Text, FString& OutError)
{
	int64 LocalCharacterId = 0;
	if (!ResolveAuthoritativeCharacter(LocalCharacterId, OutError)) return false;
	if (static_cast<uint8>(Action) > static_cast<uint8>(EMMOClientChatAction::LeaveChannel)
		|| static_cast<uint8>(ChannelKind)
			> static_cast<uint8>(EMMOClientChatChannelKind::Combat)
		|| ChannelId <= 0)
	{
		OutError = TEXT("chat_action_parameters_invalid");
		return false;
	}
	const UMMOClientCommunityStateSubsystem* Community = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientCommunityStateSubsystem>() : nullptr;
	const FMMOClientChatChannelListState Channels = Community
		? Community->GetChatChannels() : FMMOClientChatChannelListState{};
	const FMMOClientChatChannelState* Channel = Channels.Channels.FindByPredicate(
		[ChannelId, ChannelKind](const FMMOClientChatChannelState& Value)
		{
			return Value.ChannelId == ChannelId && Value.Kind == ChannelKind;
		});
	if (Action == EMMOClientChatAction::Send)
	{
		const FString Trimmed = Text.TrimStartAndEnd();
		if (!Channel || !Channel->bJoined || Trimmed.IsEmpty() || Text.Len() > 512
			|| ChannelKind == EMMOClientChatChannelKind::System
			|| ChannelKind == EMMOClientChatChannelKind::Combat)
		{
			OutError = TEXT("chat_send_not_allowed");
			return false;
		}
		if (ChannelKind == EMMOClientChatChannelKind::Whisper)
		{
			const UMMOClientSocialStateSubsystem* Social = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UMMOClientSocialStateSubsystem>() : nullptr;
			if (RecipientCharacterId <= 0 || RecipientCharacterId == LocalCharacterId
				|| (Social && Social->IsCharacterBlocked(RecipientCharacterId)))
			{
				OutError = TEXT("chat_whisper_recipient_not_allowed");
				return false;
			}
		}
		else if (RecipientCharacterId != 0)
		{
			OutError = TEXT("chat_recipient_only_valid_for_whisper");
			return false;
		}
	}
	else if (Action == EMMOClientChatAction::JoinChannel)
	{
		if ((Channel && Channel->bJoined)
			|| ChannelKind == EMMOClientChatChannelKind::System
			|| ChannelKind == EMMOClientChatChannelKind::Combat)
		{
			OutError = TEXT("chat_channel_join_not_allowed");
			return false;
		}
	}
	else if (!Channel || !Channel->bJoined)
	{
		OutError = TEXT("chat_channel_leave_not_allowed");
		return false;
	}

	FMMOClientChatIntent Intent;
	Intent.Action = Action;
	Intent.ChannelId = ChannelId;
	Intent.ChannelKind = ChannelKind;
	Intent.RecipientCharacterId = RecipientCharacterId;
	Intent.Text = Text;
	if (!SubmitIntent(FMMOClientFeatureIds::Community, FMMOClientCommandNames::ChatAction,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnChatActionRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestGuildAction(
	const EMMOClientGuildAction Action, const int64 TargetCharacterId,
	const int64 InviteId, const FString& Text, FString& OutError)
{
	int64 LocalCharacterId = 0;
	if (!ResolveAuthoritativeCharacter(LocalCharacterId, OutError)) return false;
	if (static_cast<uint8>(Action) > static_cast<uint8>(EMMOClientGuildAction::SetMotd))
	{
		OutError = TEXT("guild_action_invalid");
		return false;
	}
	const UMMOClientCommunityStateSubsystem* Community = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientCommunityStateSubsystem>() : nullptr;
	const bool bHasGuild = Community && Community->HasGuild();
	const FMMOClientGuildState Guild = bHasGuild
		? Community->GetGuild() : FMMOClientGuildState{};
	FMMOClientGuildMember TargetMember;
	const bool bTargetMember = bHasGuild
		&& Community->FindGuildMember(TargetCharacterId, TargetMember);

	switch (Action)
	{
	case EMMOClientGuildAction::Invite:
		if (!bHasGuild || TargetCharacterId <= 0 || TargetCharacterId == LocalCharacterId
			|| bTargetMember || !Community->HasGuildPermission(
				LocalCharacterId, EMMOClientGuildPermission::Invite))
		{
			OutError = TEXT("guild_invite_not_allowed");
			return false;
		}
		break;
	case EMMOClientGuildAction::AcceptInvite:
	case EMMOClientGuildAction::DeclineInvite:
		if ((Action == EMMOClientGuildAction::AcceptInvite && bHasGuild)
			|| InviteId <= 0 || !Community
			|| !Community->GetGuildInvites().ContainsByPredicate(
				[InviteId, LocalCharacterId](const FMMOClientGuildInvite& Invite)
				{
					return Invite.InviteId == InviteId
						&& Invite.InviteeCharacterId == LocalCharacterId;
				}))
		{
			OutError = bHasGuild && Action == EMMOClientGuildAction::AcceptInvite
				? TEXT("already_in_guild") : TEXT("guild_invite_not_found");
			return false;
		}
		break;
	case EMMOClientGuildAction::Leave:
		if (!bHasGuild || !Community->FindGuildMember(LocalCharacterId, TargetMember)
			|| (Guild.LeaderCharacterId == LocalCharacterId && Guild.Members.Num() > 1))
		{
			OutError = TEXT("guild_leave_not_allowed");
			return false;
		}
		break;
	case EMMOClientGuildAction::RemoveMember:
		if (!bTargetMember || TargetCharacterId == LocalCharacterId
			|| TargetCharacterId == Guild.LeaderCharacterId
			|| !Community->HasGuildPermission(
				LocalCharacterId, EMMOClientGuildPermission::RemoveMember))
		{
			OutError = TEXT("guild_remove_member_not_allowed");
			return false;
		}
		break;
	case EMMOClientGuildAction::Promote:
	case EMMOClientGuildAction::Demote:
		if (!bTargetMember || TargetCharacterId == LocalCharacterId
			|| TargetCharacterId == Guild.LeaderCharacterId
			|| !Community->HasGuildPermission(
				LocalCharacterId, EMMOClientGuildPermission::PromoteDemote))
		{
			OutError = TEXT("guild_rank_change_not_allowed");
			return false;
		}
		break;
	case EMMOClientGuildAction::SetMotd:
		if (!bHasGuild || Text.Len() > 512
			|| !Community->HasGuildPermission(
				LocalCharacterId, EMMOClientGuildPermission::ManageMotd))
		{
			OutError = TEXT("guild_motd_change_not_allowed");
			return false;
		}
		break;
	default:
		OutError = TEXT("guild_action_invalid");
		return false;
	}

	FMMOClientGuildActionIntent Intent;
	Intent.Action = Action;
	Intent.TargetCharacterId = TargetCharacterId;
	Intent.InviteId = InviteId;
	Intent.Text = Text;
	if (!SubmitIntent(FMMOClientFeatureIds::Community, FMMOClientCommandNames::GuildAction,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnGuildActionRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestTradeAction(
	const EMMOClientTradeAction Action, const int64 TradeId,
	const int64 TargetCharacterId, const int64 ItemInstanceId, const int32 Quantity,
	const int64 CurrencyId, const int64 CurrencyAmount, FString& OutError)
{
	int64 LocalCharacterId = 0;
	if (!ResolveAuthoritativeCharacter(LocalCharacterId, OutError)) return false;
	if (static_cast<uint8>(Action) > static_cast<uint8>(EMMOClientTradeAction::Cancel))
	{
		OutError = TEXT("trade_action_invalid");
		return false;
	}
	const UMMOClientEconomyStateSubsystem* Economy = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientEconomyStateSubsystem>() : nullptr;
	const bool bHasTrade = Economy && Economy->HasTradeSession();
	const FMMOClientTradeSession Trade = bHasTrade
		? Economy->GetTradeSession() : FMMOClientTradeSession{};
	FMMOClientTradeParticipant LocalParticipant;
	const bool bLocalParticipant = bHasTrade
		&& Economy->FindTradeParticipant(LocalCharacterId, LocalParticipant);
	if (Action == EMMOClientTradeAction::Invite)
	{
		if (bHasTrade || TargetCharacterId <= 0 || TargetCharacterId == LocalCharacterId)
		{
			OutError = TEXT("trade_invite_not_allowed");
			return false;
		}
	}
	else
	{
		if (!bLocalParticipant || Trade.TradeId != TradeId)
		{
			OutError = TEXT("trade_session_not_found");
			return false;
		}
		switch (Action)
		{
		case EMMOClientTradeAction::Accept:
		case EMMOClientTradeAction::Decline:
			if (Trade.Phase != EMMOClientTradePhase::Invited)
			{
				OutError = TEXT("trade_invite_phase_required");
				return false;
			}
			break;
		case EMMOClientTradeAction::SetCurrency:
			if (Trade.Phase != EMMOClientTradePhase::Negotiating || LocalParticipant.bOfferLocked
				|| CurrencyAmount < 0 || ((CurrencyAmount > 0) != (CurrencyId > 0)))
			{
				OutError = TEXT("trade_currency_offer_invalid");
				return false;
			}
			break;
		case EMMOClientTradeAction::AddItem:
		{
			const UMMOClientStateSubsystem* ClientState = GetGameInstance()
				? GetGameInstance()->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
			FMMOClientItemInstance Item;
			FMMOClientInventorySlot Slot;
			int64 ContainerId = 0;
			if (Trade.Phase != EMMOClientTradePhase::Negotiating || LocalParticipant.bOfferLocked
				|| Quantity <= 0 || !ClientState
				|| !ClientState->FindItemInstance(ItemInstanceId, Item)
				|| Quantity > Item.Quantity
				|| !ClientState->FindInventorySlotByItem(ItemInstanceId, Slot, ContainerId)
				|| LocalParticipant.Items.ContainsByPredicate(
					[ItemInstanceId](const FMMOClientTradeItemOffer& Offer)
					{
						return Offer.ItemInstanceId == ItemInstanceId;
					}))
			{
				OutError = TEXT("trade_item_offer_invalid");
				return false;
			}
			break;
		}
		case EMMOClientTradeAction::RemoveItem:
			if (Trade.Phase != EMMOClientTradePhase::Negotiating || LocalParticipant.bOfferLocked
				|| !LocalParticipant.Items.ContainsByPredicate(
					[ItemInstanceId](const FMMOClientTradeItemOffer& Offer)
					{
						return Offer.ItemInstanceId == ItemInstanceId;
					}))
			{
				OutError = TEXT("trade_item_not_offered");
				return false;
			}
			break;
		case EMMOClientTradeAction::LockOffer:
			if (Trade.Phase != EMMOClientTradePhase::Negotiating || LocalParticipant.bOfferLocked)
			{
				OutError = TEXT("trade_offer_cannot_lock");
				return false;
			}
			break;
		case EMMOClientTradeAction::Confirm:
			if (Trade.Phase != EMMOClientTradePhase::Locked
				|| !LocalParticipant.bOfferLocked || LocalParticipant.bConfirmed)
			{
				OutError = TEXT("trade_cannot_confirm");
				return false;
			}
			break;
		case EMMOClientTradeAction::Cancel:
			if (Trade.Phase == EMMOClientTradePhase::Committed
				|| Trade.Phase == EMMOClientTradePhase::Cancelled
				|| Trade.Phase == EMMOClientTradePhase::Failed)
			{
				OutError = TEXT("trade_already_terminal");
				return false;
			}
			break;
		default:
			break;
		}
	}
	FMMOClientTradeIntent Intent;
	Intent.Action = Action;
	Intent.TradeId = TradeId;
	Intent.TargetCharacterId = TargetCharacterId;
	Intent.ItemInstanceId = ItemInstanceId;
	Intent.Quantity = Quantity;
	Intent.CurrencyId = CurrencyId;
	Intent.CurrencyAmount = CurrencyAmount;
	if (!SubmitIntent(FMMOClientFeatureIds::Economy, FMMOClientCommandNames::TradeAction,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnTradeActionRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestMailAction(
	const EMMOClientMailAction Action, const int64 MailId,
	const int64 RecipientCharacterId, const FString& Subject, const FString& Body,
	const TArray<int64>& ItemInstanceIds, const int64 CurrencyId,
	const int64 CurrencyAmount, const int64 CashOnDeliveryCurrencyId,
	const int64 CashOnDeliveryAmount, FString& OutError)
{
	int64 LocalCharacterId = 0;
	if (!ResolveAuthoritativeCharacter(LocalCharacterId, OutError)) return false;
	if (static_cast<uint8>(Action) > static_cast<uint8>(EMMOClientMailAction::Delete))
	{
		OutError = TEXT("mail_action_invalid");
		return false;
	}
	const UMMOClientEconomyStateSubsystem* Economy = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientEconomyStateSubsystem>() : nullptr;
	if (Action == EMMOClientMailAction::Send)
	{
		if (RecipientCharacterId <= 0 || RecipientCharacterId == LocalCharacterId
			|| Subject.TrimStartAndEnd().IsEmpty() || Subject.Len() > 128 || Body.Len() > 4096
			|| ItemInstanceIds.Num() > 12 || CurrencyAmount < 0 || CashOnDeliveryAmount < 0
			|| ((CurrencyAmount > 0) != (CurrencyId > 0))
			|| ((CashOnDeliveryAmount > 0) != (CashOnDeliveryCurrencyId > 0)))
		{
			OutError = TEXT("mail_send_parameters_invalid");
			return false;
		}
		const UMMOClientStateSubsystem* ClientState = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
		TSet<int64> UniqueItems;
		for (const int64 ItemInstanceId : ItemInstanceIds)
		{
			FMMOClientInventorySlot Slot;
			int64 ContainerId = 0;
			if (ItemInstanceId <= 0 || UniqueItems.Contains(ItemInstanceId) || !ClientState
				|| !ClientState->FindInventorySlotByItem(ItemInstanceId, Slot, ContainerId))
			{
				OutError = TEXT("mail_attachment_item_invalid");
				return false;
			}
			UniqueItems.Add(ItemInstanceId);
		}
		if (CashOnDeliveryAmount > 0 && ItemInstanceIds.IsEmpty())
		{
			OutError = TEXT("mail_cod_requires_item_attachment");
			return false;
		}
	}
	else
	{
		FMMOClientMailMessage Mail;
		if (!Economy || !Economy->FindMail(MailId, Mail))
		{
			OutError = TEXT("mail_not_found");
			return false;
		}
		switch (Action)
		{
		case EMMOClientMailAction::MarkRead:
			if (Mail.Status != EMMOClientMailStatus::Unread)
			{
				OutError = TEXT("mail_not_unread");
				return false;
			}
			break;
		case EMMOClientMailAction::ClaimAttachments:
			if (Mail.Status == EMMOClientMailStatus::AttachmentsClaimed
				|| Mail.Status == EMMOClientMailStatus::Returned
				|| Mail.Status == EMMOClientMailStatus::Deleted
				|| (!Mail.ItemAttachments.ContainsByPredicate(
					[](const FMMOClientMailItemAttachment& Item) { return !Item.bClaimed; })
					&& !Mail.CurrencyAttachments.ContainsByPredicate(
						[](const FMMOClientMailCurrencyAttachment& Currency) { return !Currency.bClaimed; })))
			{
				OutError = TEXT("mail_has_no_claimable_attachments");
				return false;
			}
			break;
		case EMMOClientMailAction::ReturnToSender:
			if (Mail.SenderCharacterId <= 0
				|| Mail.Status == EMMOClientMailStatus::AttachmentsClaimed
				|| Mail.Status == EMMOClientMailStatus::Returned
				|| Mail.Status == EMMOClientMailStatus::Deleted)
			{
				OutError = TEXT("mail_cannot_return");
				return false;
			}
			break;
		case EMMOClientMailAction::Delete:
			if (Mail.ItemAttachments.ContainsByPredicate(
					[](const FMMOClientMailItemAttachment& Item) { return !Item.bClaimed; })
				|| Mail.CurrencyAttachments.ContainsByPredicate(
					[](const FMMOClientMailCurrencyAttachment& Currency) { return !Currency.bClaimed; }))
			{
				OutError = TEXT("mail_unclaimed_attachments_prevent_delete");
				return false;
			}
			break;
		default:
			break;
		}
	}
	FMMOClientMailIntent Intent;
	Intent.Action = Action;
	Intent.MailId = MailId;
	Intent.RecipientCharacterId = RecipientCharacterId;
	Intent.Subject = Subject;
	Intent.Body = Body;
	Intent.ItemInstanceIds = ItemInstanceIds;
	Intent.CurrencyId = CurrencyId;
	Intent.CurrencyAmount = CurrencyAmount;
	Intent.CashOnDeliveryCurrencyId = CashOnDeliveryCurrencyId;
	Intent.CashOnDeliveryAmount = CashOnDeliveryAmount;
	if (!SubmitIntent(FMMOClientFeatureIds::Economy, FMMOClientCommandNames::MailAction,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnMailActionRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::RequestAuctionAction(
	const EMMOClientAuctionAction Action, const int64 ListingId,
	const int64 ItemInstanceId, const int32 Quantity, const int64 CurrencyId,
	const int64 BidAmount, const int64 BuyoutPrice, const FString& Query,
	const int32 PageIndex, FString& OutError)
{
	int64 LocalCharacterId = 0;
	if (!ResolveAuthoritativeCharacter(LocalCharacterId, OutError)) return false;
	if (static_cast<uint8>(Action) > static_cast<uint8>(EMMOClientAuctionAction::CancelListing))
	{
		OutError = TEXT("auction_action_invalid");
		return false;
	}
	const UMMOClientEconomyStateSubsystem* Economy = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientEconomyStateSubsystem>() : nullptr;
	if (Action == EMMOClientAuctionAction::Search)
	{
		if (Query.Len() > 128 || PageIndex < 0)
		{
			OutError = TEXT("auction_search_parameters_invalid");
			return false;
		}
	}
	else if (Action == EMMOClientAuctionAction::CreateListing)
	{
		const UMMOClientStateSubsystem* ClientState = GetGameInstance()
			? GetGameInstance()->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
		FMMOClientItemInstance Item;
		FMMOClientInventorySlot Slot;
		int64 ContainerId = 0;
		if (Quantity <= 0 || CurrencyId <= 0 || BidAmount <= 0 || BuyoutPrice < 0
			|| (BuyoutPrice > 0 && BuyoutPrice < BidAmount) || !ClientState
			|| !ClientState->FindItemInstance(ItemInstanceId, Item) || Quantity > Item.Quantity
			|| !ClientState->FindInventorySlotByItem(ItemInstanceId, Slot, ContainerId))
		{
			OutError = TEXT("auction_listing_parameters_invalid");
			return false;
		}
	}
	else
	{
		FMMOClientAuctionListing Listing;
		if (!Economy || !Economy->FindAuctionListing(ListingId, Listing)
			|| Listing.Status != EMMOClientAuctionListingStatus::Active)
		{
			OutError = TEXT("active_auction_listing_not_found");
			return false;
		}
		if (Action == EMMOClientAuctionAction::Bid)
		{
			if (Listing.CurrentBid == MAX_int64)
			{
				OutError = TEXT("auction_bid_limit_reached");
				return false;
			}
			const int64 MinimumBid = Listing.CurrentBid > 0
				? Listing.CurrentBid + 1 : Listing.StartingBid;
			if (Listing.SellerCharacterId == LocalCharacterId || BidAmount < MinimumBid)
			{
				OutError = TEXT("auction_bid_not_allowed");
				return false;
			}
		}
		else if (Action == EMMOClientAuctionAction::Buyout)
		{
			if (Listing.SellerCharacterId == LocalCharacterId || Listing.BuyoutPrice <= 0)
			{
				OutError = TEXT("auction_buyout_not_allowed");
				return false;
			}
		}
		else if (Action == EMMOClientAuctionAction::CancelListing
			&& Listing.SellerCharacterId != LocalCharacterId)
		{
			OutError = TEXT("auction_cancel_not_allowed");
			return false;
		}
	}
	FMMOClientAuctionIntent Intent;
	Intent.Action = Action;
	Intent.ListingId = ListingId;
	Intent.ItemInstanceId = ItemInstanceId;
	Intent.Quantity = Quantity;
	Intent.CurrencyId = CurrencyId;
	Intent.BidAmount = BidAmount;
	Intent.BuyoutPrice = BuyoutPrice;
	Intent.Query = Query;
	Intent.PageIndex = PageIndex;
	if (!SubmitIntent(FMMOClientFeatureIds::Economy, FMMOClientCommandNames::AuctionAction,
		FInstancedStruct::Make(Intent), Intent.ClientOperationId, OutError)) return false;
	OnAuctionActionRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::SubmitIntent(
	FName FeatureId, FName CommandType, const FInstancedStruct& Payload,
	int64& OutOperationId, FString& OutError)
{
	OutOperationId = 0;
	UMMOClientCommandSubsystem* Commands = CommandSubsystem.Get();
	if (!Commands)
	{
		OutError = TEXT("command_subsystem_unavailable");
		return false;
	}
	FString PayloadText;
	const bool bExported = Payload.ExportTextItem(
		PayloadText, FInstancedStruct(), this, PPF_None, this);
	const FString CorrelationKey = bExported
		? FString::Printf(TEXT("%08x"), FCrc::StrCrc32(*PayloadText))
		: CommandType.ToString();
	OutOperationId = Commands->SubmitCommand(
		FeatureId, CommandType, Payload, CorrelationKey, -1.0f, false, OutError);
	if (OutOperationId <= 0) return false;
	LastAcceptedOperationId = OutOperationId;
	OutError.Reset();
	return true;
}

bool UMMOClientIntentSubsystem::ResolveAuthoritativeCharacter(
	int64& OutCharacterId, FString& OutError) const
{
	OutCharacterId = 0;
	const UMMOClientStateSubsystem* ClientState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
	if (!ClientState || !ClientState->HasAuthoritativeState())
	{
		OutError = TEXT("authoritative_character_not_ready");
		return false;
	}
	OutCharacterId = ClientState->GetStateViewRef().Character.CharacterId;
	if (OutCharacterId <= 0)
	{
		OutError = TEXT("authoritative_character_invalid");
		return false;
	}
	return true;
}

bool UMMOClientIntentSubsystem::ValidateNpc(
	const int64 NpcEntityId, FString& OutError) const
{
	const UMMOWorldInteractionStateSubsystem* WorldState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOWorldInteractionStateSubsystem>() : nullptr;
	FMMOClientNpcInstance Npc;
	if (!WorldState || !WorldState->FindNpc(NpcEntityId, Npc))
	{
		OutError = TEXT("npc_not_found");
		return false;
	}
	if (!Npc.bInteractionEnabled)
	{
		OutError = TEXT("npc_interaction_disabled");
		return false;
	}
	return true;
}
