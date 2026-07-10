#include "MMO/MMOClientEconomyStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientStateSubsystem.h"

namespace
{
	bool IsValidName(const FString& Value)
	{
		return !Value.TrimStartAndEnd().IsEmpty() && Value.Len() <= 64;
	}

	bool ValidateTrade(const FMMOClientTradeSession& Trade, FString& OutError)
	{
		if (Trade.TradeId <= 0 || Trade.Revision <= 0 || Trade.Participants.Num() != 2
			|| Trade.CreatedAtMs < 0 || Trade.ExpiresAtMs <= Trade.CreatedAtMs
			|| static_cast<uint8>(Trade.Phase)
				> static_cast<uint8>(EMMOClientTradePhase::Failed))
		{
			OutError = TEXT("trade_identity_or_phase_invalid");
			return false;
		}
		TSet<int64> CharacterIds;
		TSet<int64> ItemInstanceIds;
		for (const FMMOClientTradeParticipant& Participant : Trade.Participants)
		{
			if (Participant.CharacterId <= 0 || Participant.Revision <= 0
				|| !IsValidName(Participant.DisplayName) || Participant.CurrencyAmount < 0
				|| ((Participant.CurrencyAmount > 0) != (Participant.CurrencyId > 0))
				|| CharacterIds.Contains(Participant.CharacterId))
			{
				OutError = TEXT("trade_participant_invalid");
				return false;
			}
			CharacterIds.Add(Participant.CharacterId);
			for (const FMMOClientTradeItemOffer& Item : Participant.Items)
			{
				if (Item.ItemInstanceId <= 0 || Item.ItemDefinitionId <= 0 || Item.Quantity <= 0
					|| ItemInstanceIds.Contains(Item.ItemInstanceId))
				{
					OutError = TEXT("trade_item_offer_invalid");
					return false;
				}
				ItemInstanceIds.Add(Item.ItemInstanceId);
			}
		}
		if (Trade.Phase == EMMOClientTradePhase::Locked
			&& Trade.Participants.ContainsByPredicate(
				[](const FMMOClientTradeParticipant& Value) { return !Value.bOfferLocked; }))
		{
			OutError = TEXT("trade_locked_phase_without_all_offers_locked");
			return false;
		}
		if (Trade.Phase == EMMOClientTradePhase::Committed
			&& Trade.Participants.ContainsByPredicate(
				[](const FMMOClientTradeParticipant& Value) { return !Value.bConfirmed; }))
		{
			OutError = TEXT("trade_committed_phase_without_all_confirmations");
			return false;
		}
		return true;
	}

	bool ValidateMailbox(const FMMOClientMailboxState& Mailbox, FString& OutError)
	{
		if (Mailbox.OwnerCharacterId <= 0 || Mailbox.Revision <= 0
			|| Mailbox.UnreadCount < 0 || Mailbox.UnreadCount > Mailbox.Messages.Num())
		{
			OutError = TEXT("mailbox_identity_or_count_invalid");
			return false;
		}
		TSet<int64> MailIds;
		int32 ComputedUnread = 0;
		for (const FMMOClientMailMessage& Mail : Mailbox.Messages)
		{
			if (Mail.MailId <= 0 || Mail.RecipientCharacterId != Mailbox.OwnerCharacterId
				|| Mail.Revision <= 0 || Mail.SentAtMs < 0 || Mail.ExpiresAtMs <= Mail.SentAtMs
				|| Mail.Subject.TrimStartAndEnd().IsEmpty() || Mail.Subject.Len() > 128
				|| Mail.Body.Len() > 4096 || Mail.CashOnDeliveryAmount < 0
				|| ((Mail.CashOnDeliveryAmount > 0) != (Mail.CashOnDeliveryCurrencyId > 0))
				|| static_cast<uint8>(Mail.Status)
					> static_cast<uint8>(EMMOClientMailStatus::Deleted)
				|| MailIds.Contains(Mail.MailId))
			{
				OutError = TEXT("mail_message_invalid");
				return false;
			}
			MailIds.Add(Mail.MailId);
			if (Mail.Status == EMMOClientMailStatus::Unread) ++ComputedUnread;
			TSet<int32> AttachmentIds;
			for (const FMMOClientMailItemAttachment& Item : Mail.ItemAttachments)
			{
				if (Item.AttachmentId <= 0 || Item.ItemInstanceId <= 0
					|| Item.ItemDefinitionId <= 0 || Item.Quantity <= 0
					|| AttachmentIds.Contains(Item.AttachmentId))
				{
					OutError = TEXT("mail_item_attachment_invalid");
					return false;
				}
				AttachmentIds.Add(Item.AttachmentId);
			}
			for (const FMMOClientMailCurrencyAttachment& Currency : Mail.CurrencyAttachments)
			{
				if (Currency.AttachmentId <= 0 || Currency.CurrencyId <= 0 || Currency.Amount <= 0
					|| AttachmentIds.Contains(Currency.AttachmentId))
				{
					OutError = TEXT("mail_currency_attachment_invalid");
					return false;
				}
				AttachmentIds.Add(Currency.AttachmentId);
			}
		}
		if (ComputedUnread != Mailbox.UnreadCount)
		{
			OutError = TEXT("mailbox_unread_count_mismatch");
			return false;
		}
		return true;
	}

	bool ValidateListing(const FMMOClientAuctionListing& Listing, FString& OutError)
	{
		if (Listing.ListingId <= 0 || Listing.SellerCharacterId <= 0
			|| !IsValidName(Listing.SellerName) || Listing.ItemInstanceId <= 0
			|| Listing.ItemDefinitionId <= 0 || Listing.Quantity <= 0 || Listing.CurrencyId <= 0
			|| Listing.StartingBid <= 0 || Listing.CurrentBid < 0 || Listing.BuyoutPrice < 0
			|| (Listing.CurrentBid > 0 && Listing.CurrentBid < Listing.StartingBid)
			|| (Listing.BuyoutPrice > 0
				&& Listing.BuyoutPrice < FMath::Max(Listing.StartingBid, Listing.CurrentBid))
			|| Listing.CreatedAtMs < 0 || Listing.ExpiresAtMs <= Listing.CreatedAtMs
			|| Listing.Revision <= 0
			|| static_cast<uint8>(Listing.Status)
				> static_cast<uint8>(EMMOClientAuctionListingStatus::Cancelled))
		{
			OutError = TEXT("auction_listing_invalid");
			return false;
		}
		return true;
	}

	bool ValidateAuctionSearch(const FMMOClientAuctionSearchState& Search, FString& OutError)
	{
		if (Search.SearchId <= 0 || Search.Revision <= 0 || Search.PageIndex < 0
			|| Search.Query.Len() > 128 || Search.Listings.Num() > 200)
		{
			OutError = TEXT("auction_search_identity_or_page_invalid");
			return false;
		}
		TSet<int64> ListingIds;
		for (const FMMOClientAuctionListing& Listing : Search.Listings)
		{
			if (!ValidateListing(Listing, OutError) || ListingIds.Contains(Listing.ListingId))
			{
				if (OutError.IsEmpty()) OutError = TEXT("auction_listing_duplicated");
				return false;
			}
			ListingIds.Add(Listing.ListingId);
		}
		return true;
	}
}

void UMMOClientEconomyStateSubsystem::Deinitialize()
{
	ClearAuthoritativeEconomyState();
	Super::Deinitialize();
}

bool UMMOClientEconomyStateSubsystem::ApplyTradeSession(
	const FMMOClientTradeSession& Snapshot, FString& OutError)
{
	if (!ValidateTrade(Snapshot, OutError)) return false;
	const UMMOClientStateSubsystem* ClientState = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
	if (ClientState && ClientState->HasAuthoritativeState())
	{
		const int64 LocalCharacterId = ClientState->GetStateViewRef().Character.CharacterId;
		if (!Snapshot.Participants.ContainsByPredicate(
			[LocalCharacterId](const FMMOClientTradeParticipant& Participant)
			{
				return Participant.CharacterId == LocalCharacterId;
			}))
		{
			OutError = TEXT("trade_does_not_include_local_character");
			return false;
		}
	}
	if (TradeSession.TradeId != 0 && TradeSession.TradeId != Snapshot.TradeId)
	{
		OutError = TEXT("trade_identity_conflict");
		return false;
	}
	if (TradeSession.Revision != 0 && Snapshot.Revision < TradeSession.Revision)
	{
		OutError = TEXT("trade_revision_regressed");
		return false;
	}
	TradeSession = Snapshot;
	OnTradeStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOClientEconomyStateSubsystem::ApplyMailboxSnapshot(
	const FMMOClientMailboxState& Snapshot, FString& OutError)
{
	if (!ValidateMailbox(Snapshot, OutError)) return false;
	if (Mailbox.OwnerCharacterId != 0 && Mailbox.OwnerCharacterId != Snapshot.OwnerCharacterId)
	{
		OutError = TEXT("mailbox_owner_conflict");
		return false;
	}
	if (Mailbox.Revision != 0 && Snapshot.Revision < Mailbox.Revision)
	{
		OutError = TEXT("mailbox_revision_regressed");
		return false;
	}
	Mailbox = Snapshot;
	OnMailboxStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOClientEconomyStateSubsystem::ApplyAuctionSearch(
	const FMMOClientAuctionSearchState& Snapshot, FString& OutError)
{
	if (!ValidateAuctionSearch(Snapshot, OutError)) return false;
	if (AuctionSearch.SearchId == Snapshot.SearchId && AuctionSearch.Revision != 0
		&& Snapshot.Revision < AuctionSearch.Revision)
	{
		OutError = TEXT("auction_search_revision_regressed");
		return false;
	}
	AuctionSearch = Snapshot;
	OnAuctionStateChanged.Broadcast();
	OutError.Reset();
	return true;
}

void UMMOClientEconomyStateSubsystem::ClearTradeSession()
{
	if (TradeSession.TradeId == 0) return;
	TradeSession = FMMOClientTradeSession{};
	OnTradeStateChanged.Broadcast();
}

void UMMOClientEconomyStateSubsystem::ClearAuthoritativeEconomyState()
{
	const bool bHadMailbox = Mailbox.OwnerCharacterId > 0;
	const bool bHadAuction = AuctionSearch.SearchId > 0;
	ClearTradeSession();
	Mailbox = FMMOClientMailboxState{};
	AuctionSearch = FMMOClientAuctionSearchState{};
	if (bHadMailbox) OnMailboxStateChanged.Broadcast();
	if (bHadAuction) OnAuctionStateChanged.Broadcast();
}

bool UMMOClientEconomyStateSubsystem::FindTradeParticipant(
	const int64 CharacterId, FMMOClientTradeParticipant& OutParticipant) const
{
	OutParticipant = FMMOClientTradeParticipant{};
	if (const FMMOClientTradeParticipant* Participant = TradeSession.Participants.FindByPredicate(
		[CharacterId](const FMMOClientTradeParticipant& Value)
		{
			return Value.CharacterId == CharacterId;
		}))
	{
		OutParticipant = *Participant;
		return true;
	}
	return false;
}

bool UMMOClientEconomyStateSubsystem::FindMail(
	const int64 MailId, FMMOClientMailMessage& OutMail) const
{
	OutMail = FMMOClientMailMessage{};
	if (const FMMOClientMailMessage* Mail = Mailbox.Messages.FindByPredicate(
		[MailId](const FMMOClientMailMessage& Value) { return Value.MailId == MailId; }))
	{
		OutMail = *Mail;
		return true;
	}
	return false;
}

bool UMMOClientEconomyStateSubsystem::FindAuctionListing(
	const int64 ListingId, FMMOClientAuctionListing& OutListing) const
{
	OutListing = FMMOClientAuctionListing{};
	if (const FMMOClientAuctionListing* Listing = AuctionSearch.Listings.FindByPredicate(
		[ListingId](const FMMOClientAuctionListing& Value) { return Value.ListingId == ListingId; }))
	{
		OutListing = *Listing;
		return true;
	}
	return false;
}
