#pragma once

#include "CoreMinimal.h"
#include "MMOEconomyTypes.generated.h"

UENUM(BlueprintType)
enum class EMMOClientTradePhase : uint8
{
	Invited = 0,
	Negotiating = 1,
	Locked = 2,
	Committed = 3,
	Cancelled = 4,
	Failed = 5
};

UENUM(BlueprintType)
enum class EMMOClientTradeAction : uint8
{
	Invite = 0,
	Accept = 1,
	Decline = 2,
	SetCurrency = 3,
	AddItem = 4,
	RemoveItem = 5,
	LockOffer = 6,
	Confirm = 7,
	Cancel = 8
};

UENUM(BlueprintType)
enum class EMMOClientMailStatus : uint8
{
	Unread = 0,
	Read = 1,
	AttachmentsClaimed = 2,
	Returned = 3,
	Deleted = 4
};

UENUM(BlueprintType)
enum class EMMOClientMailAction : uint8
{
	Send = 0,
	MarkRead = 1,
	ClaimAttachments = 2,
	ReturnToSender = 3,
	Delete = 4
};

UENUM(BlueprintType)
enum class EMMOClientAuctionListingStatus : uint8
{
	Active = 0,
	Sold = 1,
	Expired = 2,
	Cancelled = 3
};

UENUM(BlueprintType)
enum class EMMOClientAuctionAction : uint8
{
	Search = 0,
	CreateListing = 1,
	Bid = 2,
	Buyout = 3,
	CancelListing = 4
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientTradeItemOffer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 ItemDefinitionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int32 Quantity = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientTradeParticipant
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 CurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 CurrencyAmount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	TArray<FMMOClientTradeItemOffer> Items;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	bool bAcceptedInvite = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	bool bOfferLocked = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	bool bConfirmed = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientTradeSession
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 TradeId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	EMMOClientTradePhase Phase = EMMOClientTradePhase::Invited;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	TArray<FMMOClientTradeParticipant> Participants;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 ExpiresAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMailItemAttachment
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int32 AttachmentId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 ItemDefinitionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	bool bClaimed = false;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMailCurrencyAttachment
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int32 AttachmentId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 CurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 Amount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	bool bClaimed = false;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMailMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 MailId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 SenderCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	FString SenderName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 RecipientCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	FString Subject;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	FString Body;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	EMMOClientMailStatus Status = EMMOClientMailStatus::Unread;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	TArray<FMMOClientMailItemAttachment> ItemAttachments;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	TArray<FMMOClientMailCurrencyAttachment> CurrencyAttachments;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 CashOnDeliveryCurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 CashOnDeliveryAmount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 SentAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 ExpiresAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMailboxState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 OwnerCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	TArray<FMMOClientMailMessage> Messages;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int32 UnreadCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientAuctionListing
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 ListingId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 SellerCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	FString SellerName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 ItemDefinitionId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 CurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 StartingBid = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 CurrentBid = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 BuyoutPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 HighestBidderCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	EMMOClientAuctionListingStatus Status = EMMOClientAuctionListingStatus::Active;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 CreatedAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 ExpiresAtMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientAuctionSearchState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 SearchId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	FString Query;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int32 PageIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	bool bHasMore = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	TArray<FMMOClientAuctionListing> Listings;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientTradeIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	EMMOClientTradeAction Action = EMMOClientTradeAction::Invite;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 TradeId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 TargetCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 CurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Trade")
	int64 CurrencyAmount = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMailIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	EMMOClientMailAction Action = EMMOClientMailAction::Send;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 MailId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 RecipientCharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	FString Subject;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	FString Body;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	TArray<int64> ItemInstanceIds;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 CurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 CurrencyAmount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 CashOnDeliveryCurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Mail")
	int64 CashOnDeliveryAmount = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientAuctionIntent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Intent")
	int64 ClientOperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	EMMOClientAuctionAction Action = EMMOClientAuctionAction::Search;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 ListingId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 ItemInstanceId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 CurrencyId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 BidAmount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int64 BuyoutPrice = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	FString Query;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Auction")
	int32 PageIndex = 0;
};
