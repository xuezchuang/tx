#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Client/MMOCommunityTypes.h"
#include "MMO/Client/MMOEconomyTypes.h"
#include "MMO/Client/MMOSocialTypes.h"
#include "MMOClientViewModels.generated.h"

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientResourceBarView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	EMMOClientResourceType Type = EMMOClientResourceType::Health;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	float Current = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	float Maximum = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	float Normalized = 0.0f;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientCastBarView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	float Progress = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	float RemainingSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientSkillCastState State;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientUnitStatusView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientResourceBarView Health;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientResourceBarView Mana;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientResourceBarView Stamina;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bShowMana = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bShowStamina = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	EMMOClientTargetDisposition Disposition = EMMOClientTargetDisposition::Unknown;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientStatusEffect> StatusEffects;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientCharacterHudView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bAuthoritativeOnline = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientCharacterSummary Character;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientResourceBarView Health;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientResourceBarView Mana;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientResourceBarView Stamina;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientCastBarView CastBar;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientTargetSelection CurrentTarget;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientInventoryPanelView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bAuthoritative = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientCharacterSummary Character;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientItemInstance> Items;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientInventoryContainer> Containers;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientEquippedItem> EquippedItems;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientQuestTrackerView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bAuthoritative = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientQuestState> ActiveQuests;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientLootPanelView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bExpired = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bEligible = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientLootInstance Loot;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientLootItem> ClaimableItems;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientLootCurrency> ClaimableCurrencies;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientShopOfferPanelView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientShopOfferState Offer;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int32 PurchasedQuantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int64 PurchaseLimitResetsAtMs = 0;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientShopPanelView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bValid = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int64 ShopId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int64 ShopRevision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int64 PurchaseLedgerRevision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientShopOfferPanelView> Offers;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientCombatLogView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientCombatFeedEntry> Entries;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientSocialPanelView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bInParty = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientPartyState Party;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientPartyMember LocalMember;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientPartyInvite> PartyInvites;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bHasFriendList = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientFriendListState FriendList;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientCommunityPanelView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bHasChat = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientChatChannelListState ChatChannels;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	int64 ActiveChatChannelId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientChatMessage> ActiveChannelMessages;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bInGuild = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientGuildState Guild;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientGuildMember LocalGuildMember;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientGuildRank LocalGuildRank;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	TArray<FMMOClientGuildInvite> GuildInvites;
};

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientEconomyPanelView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bHasTrade = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientTradeSession Trade;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientTradeParticipant LocalTradeParticipant;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientTradeParticipant RemoteTradeParticipant;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bHasMailbox = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientMailboxState Mailbox;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	bool bHasAuctionSearch = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|UI")
	FMMOClientAuctionSearchState AuctionSearch;
};
