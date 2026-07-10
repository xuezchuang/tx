#include "MMO/MMOClientViewModelLibrary.h"

#include "Attributes/AttributeComponent.h"
#include "Character/PlayerCharacter.h"
#include "Engine/GameInstance.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientSocialStateSubsystem.h"
#include "MMO/MMOClientCommunityStateSubsystem.h"
#include "MMO/MMOClientEconomyStateSubsystem.h"
#include "MMO/MMOClientTargetingSubsystem.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "Quest/QuestComponent.h"
#include "Skill/SkillComponent.h"

namespace
{
	FMMOClientResourceBarView MakeResourceBar(
		const EMMOClientResourceType Type, const float Current, const float Maximum)
	{
		FMMOClientResourceBarView View;
		View.Type = Type;
		View.Maximum = FMath::Max(0.0f, Maximum);
		View.Current = FMath::Clamp(Current, 0.0f, View.Maximum);
		View.Normalized = View.Maximum > 0.0f
			? FMath::Clamp(View.Current / View.Maximum, 0.0f, 1.0f) : 0.0f;
		return View;
	}
}

bool UMMOClientViewModelLibrary::BuildCharacterHudView(
	const APlayerCharacter* Player, const int64 ServerNowMs, FMMOClientCharacterHudView& OutView)
{
	OutView = FMMOClientCharacterHudView{};
	if (!IsValid(Player)) return false;
	const UAttributeComponent* Attributes = Player->GetAttributeComponent();
	if (!Attributes) return false;

	const UGameInstance* GameInstance = Player->GetGameInstance();
	const UMMOClientStateSubsystem* ClientState = GameInstance
		? GameInstance->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
	OutView.bAuthoritativeOnline = ClientState && ClientState->HasAuthoritativeState();
	if (OutView.bAuthoritativeOnline)
	{
		OutView.Character = ClientState->GetCharacterSummary();
	}
	else
	{
		OutView.Character.CharacterName = Player->GetName();
		OutView.Character.Level = Attributes->GetLevel();
		OutView.Character.Experience = Attributes->GetExperience();
	}
	OutView.Health = MakeResourceBar(EMMOClientResourceType::Health,
		Attributes->GetCurrentHealth(), Attributes->GetMaxHealthValue());
	OutView.Mana = MakeResourceBar(EMMOClientResourceType::Mana,
		Attributes->GetCurrentMana(), Attributes->GetMaxManaValue());
	OutView.Stamina = MakeResourceBar(EMMOClientResourceType::Stamina,
		Attributes->GetCurrentStamina(), Attributes->GetMaxStaminaValue());

	if (const USkillComponent* Skills = Player->GetSkillComponent())
	{
		OutView.CastBar.State = Skills->GetAuthoritativeSkillCastState();
		OutView.CastBar.bActive = Skills->IsAuthoritativeSkillCastActive();
		OutView.CastBar.Progress = Skills->GetAuthoritativeSkillCastProgress(ServerNowMs);
		if (OutView.CastBar.bActive && ServerNowMs > 0)
		{
			OutView.CastBar.RemainingSeconds = static_cast<float>(FMath::Max<int64>(0,
				OutView.CastBar.State.CompletesAtMs - ServerNowMs)) / 1000.0f;
		}
	}
	if (const UMMOClientTargetingSubsystem* Targeting = GameInstance
		? GameInstance->GetSubsystem<UMMOClientTargetingSubsystem>() : nullptr)
	{
		OutView.CurrentTarget = Targeting->GetCurrentTarget();
	}
	OutView.bValid = true;
	return true;
}

bool UMMOClientViewModelLibrary::BuildInventoryPanelView(
	const UMMOClientStateSubsystem* ClientState, FMMOClientInventoryPanelView& OutView)
{
	OutView = FMMOClientInventoryPanelView{};
	if (!ClientState || !ClientState->HasAuthoritativeState()) return false;
	const FMMOClientCharacterStateView State = ClientState->GetStateView();
	OutView.bAuthoritative = true;
	OutView.Character = State.Character;
	OutView.Items = State.ItemInstances;
	OutView.Containers = State.InventoryContainers;
	OutView.EquippedItems = State.EquippedItems;
	return true;
}

bool UMMOClientViewModelLibrary::BuildQuestTrackerView(
	const UQuestComponent* QuestComponent, FMMOClientQuestTrackerView& OutView)
{
	OutView = FMMOClientQuestTrackerView{};
	if (!QuestComponent || !QuestComponent->IsAuthoritativeQuestJournalActive()) return false;
	const FMMOClientQuestJournal Journal = QuestComponent->GetAuthoritativeQuestJournal();
	OutView.bAuthoritative = true;
	OutView.Revision = Journal.Revision;
	OutView.ActiveQuests = Journal.ActiveQuests;
	return true;
}

bool UMMOClientViewModelLibrary::BuildLootPanelView(
	const UMMOWorldInteractionStateSubsystem* WorldState, const int64 LootInstanceId,
	const int64 CharacterId, const int64 ServerNowMs, FMMOClientLootPanelView& OutView)
{
	OutView = FMMOClientLootPanelView{};
	if (!WorldState || CharacterId <= 0
		|| !WorldState->FindLoot(LootInstanceId, OutView.Loot)) return false;
	OutView.bExpired = WorldState->IsLootExpired(LootInstanceId, ServerNowMs);
	OutView.bEligible = OutView.Loot.EligibleCharacterIds.IsEmpty()
		|| OutView.Loot.EligibleCharacterIds.Contains(CharacterId);
	OutView.ClaimableItems = WorldState->GetClaimableLootItems(
		LootInstanceId, CharacterId, ServerNowMs);
	OutView.ClaimableCurrencies = WorldState->GetClaimableLootCurrencies(
		LootInstanceId, CharacterId, ServerNowMs);
	OutView.bValid = true;
	return true;
}

bool UMMOClientViewModelLibrary::BuildShopPanelView(
	const UMMOWorldInteractionStateSubsystem* WorldState, const int64 ShopId,
	const int64 CharacterId, FMMOClientShopPanelView& OutView)
{
	OutView = FMMOClientShopPanelView{};
	FMMOClientShopState Shop;
	if (!WorldState || CharacterId <= 0 || !WorldState->FindShop(ShopId, Shop)) return false;
	FMMOClientShopPurchaseLedger Ledger;
	const bool bHasLedger = WorldState->FindShopPurchaseLedger(CharacterId, Ledger);
	OutView.ShopId = Shop.ShopId;
	OutView.ShopRevision = Shop.Revision;
	OutView.PurchaseLedgerRevision = bHasLedger ? Ledger.Revision : 0;
	for (const FMMOClientShopOfferState& Offer : Shop.Offers)
	{
		FMMOClientShopOfferPanelView Entry;
		Entry.Offer = Offer;
		if (bHasLedger)
		{
			if (const FMMOClientShopPurchaseLedgerEntry* LedgerEntry = Ledger.Entries.FindByPredicate(
				[ShopId, &Offer](const FMMOClientShopPurchaseLedgerEntry& Value)
				{
					return Value.ShopId == ShopId && Value.OfferId == Offer.OfferId;
				}))
			{
				Entry.PurchasedQuantity = LedgerEntry->PurchasedQuantity;
				Entry.PurchaseLimitResetsAtMs = LedgerEntry->NextResetAtMs;
			}
		}
		OutView.Offers.Add(Entry);
	}
	OutView.bValid = true;
	return true;
}

void UMMOClientViewModelLibrary::BuildCombatLogView(
	const UMMOCombatStateSubsystem* CombatState, const int32 MaximumEntries,
	FMMOClientCombatLogView& OutView)
{
	OutView = FMMOClientCombatLogView{};
	if (!CombatState || MaximumEntries <= 0) return;
	const TArray<FMMOClientCombatFeedEntry> Feed = CombatState->GetCombatFeed();
	const int32 Count = FMath::Min(FMath::Clamp(MaximumEntries, 1, 1000), Feed.Num());
	if (Count > 0) OutView.Entries.Append(&Feed[Feed.Num() - Count], Count);
}

bool UMMOClientViewModelLibrary::BuildSocialPanelView(
	const UMMOClientSocialStateSubsystem* SocialState, const int64 LocalCharacterId,
	FMMOClientSocialPanelView& OutView)
{
	OutView = FMMOClientSocialPanelView{};
	if (!SocialState || LocalCharacterId <= 0) return false;
	OutView.PartyInvites = SocialState->GetPartyInvites();
	if (SocialState->HasParty())
	{
		if (!SocialState->FindPartyMember(LocalCharacterId, OutView.LocalMember)) return false;
		OutView.Party = SocialState->GetParty();
		OutView.bInParty = true;
	}
	if (SocialState->HasFriendList())
	{
		const FMMOClientFriendListState Friends = SocialState->GetFriendList();
		if (Friends.OwnerCharacterId != LocalCharacterId) return false;
		OutView.FriendList = Friends;
		OutView.bHasFriendList = true;
	}
	return OutView.bInParty || OutView.bHasFriendList || !OutView.PartyInvites.IsEmpty();
}

bool UMMOClientViewModelLibrary::BuildCommunityPanelView(
	const UMMOClientCommunityStateSubsystem* CommunityState,
	const int64 LocalCharacterId, const int32 MaximumChatEntries,
	FMMOClientCommunityPanelView& OutView)
{
	OutView = FMMOClientCommunityPanelView{};
	if (!CommunityState || LocalCharacterId <= 0) return false;
	OutView.ChatChannels = CommunityState->GetChatChannels();
	if (OutView.ChatChannels.OwnerCharacterId > 0)
	{
		if (OutView.ChatChannels.OwnerCharacterId != LocalCharacterId) return false;
		OutView.bHasChat = true;
		OutView.ActiveChatChannelId = CommunityState->GetActiveChatChannelId();
		OutView.ActiveChannelMessages = CommunityState->GetChatMessages(
			OutView.ActiveChatChannelId, MaximumChatEntries);
	}
	OutView.GuildInvites = CommunityState->GetGuildInvites();
	if (CommunityState->HasGuild())
	{
		if (!CommunityState->FindGuildMember(LocalCharacterId, OutView.LocalGuildMember)
			|| !CommunityState->FindGuildRank(
				OutView.LocalGuildMember.RankId, OutView.LocalGuildRank)) return false;
		OutView.Guild = CommunityState->GetGuild();
		OutView.bInGuild = true;
	}
	return OutView.bHasChat || OutView.bInGuild || !OutView.GuildInvites.IsEmpty();
}

bool UMMOClientViewModelLibrary::BuildEconomyPanelView(
	const UMMOClientEconomyStateSubsystem* EconomyState,
	const int64 LocalCharacterId, FMMOClientEconomyPanelView& OutView)
{
	OutView = FMMOClientEconomyPanelView{};
	if (!EconomyState || LocalCharacterId <= 0) return false;
	if (EconomyState->HasTradeSession())
	{
		OutView.Trade = EconomyState->GetTradeSession();
		if (!EconomyState->FindTradeParticipant(
			LocalCharacterId, OutView.LocalTradeParticipant)) return false;
		for (const FMMOClientTradeParticipant& Participant : OutView.Trade.Participants)
		{
			if (Participant.CharacterId != LocalCharacterId)
			{
				OutView.RemoteTradeParticipant = Participant;
				break;
			}
		}
		OutView.bHasTrade = OutView.RemoteTradeParticipant.CharacterId > 0;
	}
	if (EconomyState->HasMailbox())
	{
		OutView.Mailbox = EconomyState->GetMailbox();
		if (OutView.Mailbox.OwnerCharacterId != LocalCharacterId) return false;
		OutView.bHasMailbox = true;
	}
	if (EconomyState->HasAuctionSearch())
	{
		OutView.AuctionSearch = EconomyState->GetAuctionSearch();
		OutView.bHasAuctionSearch = true;
	}
	return OutView.bHasTrade || OutView.bHasMailbox || OutView.bHasAuctionSearch;
}
