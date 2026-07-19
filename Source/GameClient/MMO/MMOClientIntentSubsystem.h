#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Client/MMOCommunityTypes.h"
#include "MMO/Client/MMOEconomyTypes.h"
#include "MMO/Client/MMOSocialTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOClientIntentSubsystem.generated.h"

class UMMOClientCommandSubsystem;
struct FInstancedStruct;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMONpcInteractionRequestedSignature, const FMMOClientNpcInteractionIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOOpenLootRequestedSignature, const FMMOClientOpenLootIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOClaimLootRequestedSignature, const FMMOClientClaimLootIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOOpenShopRequestedSignature, const FMMOClientOpenShopIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOBuyShopOfferRequestedSignature, const FMMOClientBuyShopOfferIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOSellItemRequestedSignature, const FMMOClientSellItemIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOQuestMutationRequestedSignature, const FMMOClientQuestMutationIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOPartyActionRequestedSignature, const FMMOClientPartyActionIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOFriendActionRequestedSignature, const FMMOClientFriendActionIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOChatActionRequestedSignature, const FMMOClientChatIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOGuildActionRequestedSignature, const FMMOClientGuildActionIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOTradeActionRequestedSignature, const FMMOClientTradeIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOMailActionRequestedSignature, const FMMOClientMailIntent&, Intent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOAuctionActionRequestedSignature, const FMMOClientAuctionIntent&, Intent);

// Validates UI/input requests against current client projections, then submits
// through UMMOClientCommandSubsystem. The delegates below are post-dispatch
// observation hooks for UI/telemetry; transport adapters must register command
// handlers instead of subscribing to them, which avoids double sending.
UCLASS()
class GAMECLIENT_API UMMOClientIntentSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMONpcInteractionRequestedSignature OnNpcInteractionRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOOpenLootRequestedSignature OnOpenLootRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOClaimLootRequestedSignature OnClaimLootRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOOpenShopRequestedSignature OnOpenShopRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOBuyShopOfferRequestedSignature OnBuyShopOfferRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOSellItemRequestedSignature OnSellItemRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOQuestMutationRequestedSignature OnQuestMutationRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOPartyActionRequestedSignature OnPartyActionRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOFriendActionRequestedSignature OnFriendActionRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOChatActionRequestedSignature OnChatActionRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOGuildActionRequestedSignature OnGuildActionRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOTradeActionRequestedSignature OnTradeActionRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOMailActionRequestedSignature OnMailActionRequested;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Intent")
	FOnMMOAuctionActionRequestedSignature OnAuctionActionRequested;

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestNpcInteraction(int64 NpcEntityId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestOpenLoot(int64 LootInstanceId, int64 ServerNowMs, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestClaimLoot(int64 LootInstanceId, const TArray<int32>& EntryInstanceIds,
		int64 ServerNowMs, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestOpenShop(int64 NpcEntityId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestBuyShopOffer(int64 NpcEntityId, int64 ShopId, int64 OfferId,
		int32 Quantity, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestSellItem(int64 NpcEntityId, int64 ItemInstanceId,
		int32 Quantity, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestQuestMutation(int64 QuestId, EMMOClientQuestMutationAction Action,
		int64 NpcEntityId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestPartyAction(EMMOClientPartyAction Action, int64 TargetCharacterId,
		int64 InviteId, EMMOClientPartyLootRule LootRule,
		int64 LootMasterCharacterId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestFriendAction(EMMOClientFriendAction Action,
		int64 TargetCharacterId, int64 RequestId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestChatAction(EMMOClientChatAction Action, int64 ChannelId,
		EMMOClientChatChannelKind ChannelKind, int64 RecipientCharacterId,
		const FString& Text, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestGuildAction(EMMOClientGuildAction Action,
		int64 TargetCharacterId, int64 InviteId, const FString& Text, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestTradeAction(EMMOClientTradeAction Action, int64 TradeId,
		int64 TargetCharacterId, int64 ItemInstanceId, int32 Quantity,
		int64 CurrencyId, int64 CurrencyAmount, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestMailAction(EMMOClientMailAction Action, int64 MailId,
		int64 RecipientCharacterId, const FString& Subject, const FString& Body,
		const TArray<int64>& ItemInstanceIds, int64 CurrencyId, int64 CurrencyAmount,
		int64 CashOnDeliveryCurrencyId, int64 CashOnDeliveryAmount, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Intent")
	bool RequestAuctionAction(EMMOClientAuctionAction Action, int64 ListingId,
		int64 ItemInstanceId, int32 Quantity, int64 CurrencyId,
		int64 BidAmount, int64 BuyoutPrice, const FString& Query,
		int32 PageIndex, FString& OutError);

	// Most recently accepted handle; rejected attempts intentionally do not
	// erase it. Observe the typed intent for per-attempt correlation.
	UFUNCTION(BlueprintPure, Category = "MMO|Intent")
	int64 GetLastAcceptedOperationId() const { return LastAcceptedOperationId; }

private:
	bool SubmitIntent(FName FeatureId, FName CommandType,
		const FInstancedStruct& Payload, int64& OutOperationId, FString& OutError);
	bool ResolveAuthoritativeCharacter(int64& OutCharacterId, FString& OutError) const;
	bool ValidateNpc(int64 NpcEntityId, FString& OutError) const;

	TWeakObjectPtr<UMMOClientCommandSubsystem> CommandSubsystem;
	int64 LastAcceptedOperationId = 0;
};
