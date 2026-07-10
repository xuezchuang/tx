#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOEconomyTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOClientEconomyStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOTradeStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOMailboxStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOAuctionStateChangedSignature);

UCLASS()
class GAMECLIENT_API UMMOClientEconomyStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Trade")
	FOnMMOTradeStateChangedSignature OnTradeStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Mail")
	FOnMMOMailboxStateChangedSignature OnMailboxStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Auction")
	FOnMMOAuctionStateChangedSignature OnAuctionStateChanged;

	bool ApplyTradeSession(const FMMOClientTradeSession& Snapshot, FString& OutError);
	bool ApplyMailboxSnapshot(const FMMOClientMailboxState& Snapshot, FString& OutError);
	bool ApplyAuctionSearch(const FMMOClientAuctionSearchState& Snapshot, FString& OutError);

	void ClearTradeSession();
	void ClearAuthoritativeEconomyState();

	UFUNCTION(BlueprintPure, Category = "MMO|Trade")
	bool HasTradeSession() const { return TradeSession.TradeId > 0 && TradeSession.Revision > 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Trade")
	FMMOClientTradeSession GetTradeSession() const { return TradeSession; }

	UFUNCTION(BlueprintPure, Category = "MMO|Trade")
	bool FindTradeParticipant(int64 CharacterId, FMMOClientTradeParticipant& OutParticipant) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Mail")
	bool HasMailbox() const { return Mailbox.OwnerCharacterId > 0 && Mailbox.Revision > 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Mail")
	FMMOClientMailboxState GetMailbox() const { return Mailbox; }

	UFUNCTION(BlueprintPure, Category = "MMO|Mail")
	bool FindMail(int64 MailId, FMMOClientMailMessage& OutMail) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Auction")
	bool HasAuctionSearch() const { return AuctionSearch.SearchId > 0 && AuctionSearch.Revision > 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Auction")
	FMMOClientAuctionSearchState GetAuctionSearch() const { return AuctionSearch; }

	UFUNCTION(BlueprintPure, Category = "MMO|Auction")
	bool FindAuctionListing(int64 ListingId, FMMOClientAuctionListing& OutListing) const;

private:
	UPROPERTY(VisibleAnywhere, Category = "MMO|Trade")
	FMMOClientTradeSession TradeSession;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Mail")
	FMMOClientMailboxState Mailbox;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Auction")
	FMMOClientAuctionSearchState AuctionSearch;
};
