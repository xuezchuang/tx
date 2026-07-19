#include "MMO/MMOClientEconomyStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientIntentSubsystem.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientViewModelLibrary.h"
#include "Tests/MMOClientTestCommandAdapter.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientEconomyStateTest,
	"GameClient.MMO.Economy.TradeMailAuction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientEconomyStateTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	GameInstance->AddToRoot();
	GameInstance->Init();
	UMMOClientStateSubsystem* ClientState = GameInstance->GetSubsystem<UMMOClientStateSubsystem>();
	UMMOClientEconomyStateSubsystem* Economy =
		GameInstance->GetSubsystem<UMMOClientEconomyStateSubsystem>();
	UMMOClientIntentSubsystem* Intents = GameInstance->GetSubsystem<UMMOClientIntentSubsystem>();
	if (!TestNotNull(TEXT("Client state exists"), ClientState)
		|| !TestNotNull(TEXT("Economy state exists"), Economy)
		|| !TestNotNull(TEXT("Intent subsystem exists"), Intents))
	{
		GameInstance->Shutdown();
		GameInstance->RemoveFromRoot();
		return false;
	}

	FString Error;
	if (!TestTrue(TEXT("Test command adapter registers"),
		MMOClientTestCommandAdapter::RegisterAll(GameInstance, Error)))
	{
		GameInstance->Shutdown();
		GameInstance->RemoveFromRoot();
		return false;
	}
	mmo::CharacterBootstrapSnapshot Snapshot;
	Snapshot.account_id = mmo::AccountId{1001};
	Snapshot.character_id = mmo::CharacterId{2001};
	Snapshot.entity_id = mmo::EntityId{3001};
	Snapshot.character_name = "EconomyHero";
	Snapshot.level = 20;
	Snapshot.character_revision = 1;
	Snapshot.item_registry.account_id = Snapshot.account_id;
	Snapshot.item_registry.revision = 1;
	mmo::ItemInstance Item;
	Item.instance_id = mmo::ItemInstanceId{7001};
	Item.definition_id = mmo::ItemId{601};
	Item.owner_account_id = Snapshot.account_id;
	Item.owner_character_id = Snapshot.character_id;
	Item.quantity = 3;
	Snapshot.item_registry.instances.push_back(Item);
	Snapshot.inventory.character_id = Snapshot.character_id;
	Snapshot.inventory.revision = 1;
	Snapshot.inventory.containers.push_back({
		mmo::InventoryContainerId{8001},
		mmo::CharacterInventoryContainerKind::Backpack,
		{}, 20, 1, {{0, Item.instance_id}}});
	Snapshot.equipment.character_id = Snapshot.character_id;
	Snapshot.equipment.revision = 1;
	mmo::CharacterBootstrapResult Bootstrap;
	Bootstrap.code = mmo::ResultCode::Success;
	Bootstrap.snapshot = MoveTemp(Snapshot);
	TestTrue(TEXT("Character fixture applies"),
		ClientState->ApplyCharacterBootstrap(Bootstrap, Error));

	FMMOClientTradeSession Trade;
	Trade.TradeId = 9001;
	Trade.Phase = EMMOClientTradePhase::Negotiating;
	Trade.CreatedAtMs = 10'000;
	Trade.ExpiresAtMs = 20'000;
	Trade.Revision = 2;
	FMMOClientTradeParticipant Local;
	Local.CharacterId = 2001;
	Local.DisplayName = TEXT("EconomyHero");
	Local.bAcceptedInvite = true;
	Local.Revision = 1;
	FMMOClientTradeParticipant Remote = Local;
	Remote.CharacterId = 2002;
	Remote.DisplayName = TEXT("Trader");
	Trade.Participants = {Local, Remote};
	TestTrue(TEXT("Trade session applies"), Economy->ApplyTradeSession(Trade, Error));
	TestTrue(TEXT("Inventory item can produce trade offer intent"),
		Intents->RequestTradeAction(EMMOClientTradeAction::AddItem,
			9001, 0, 7001, 2, 0, 0, Error));
	TestTrue(TEXT("Negotiating offer can be locked"),
		Intents->RequestTradeAction(EMMOClientTradeAction::LockOffer,
			9001, 0, 0, 0, 0, 0, Error));
	TestFalse(TEXT("Negotiating trade cannot confirm before lock snapshot"),
		Intents->RequestTradeAction(EMMOClientTradeAction::Confirm,
			9001, 0, 0, 0, 0, 0, Error));
	FMMOClientTradeSession InvalidTrade = Trade;
	InvalidTrade.Revision = 3;
	InvalidTrade.Participants[1].CharacterId = 2001;
	TestFalse(TEXT("Duplicate trade participant is rejected"),
		Economy->ApplyTradeSession(InvalidTrade, Error));
	TestEqual(TEXT("Rejected trade preserves revision"),
		Economy->GetTradeSession().Revision, static_cast<int64>(2));

	FMMOClientMailboxState Mailbox;
	Mailbox.OwnerCharacterId = 2001;
	Mailbox.UnreadCount = 1;
	Mailbox.Revision = 4;
	FMMOClientMailMessage Mail;
	Mail.MailId = 10001;
	Mail.SenderCharacterId = 2002;
	Mail.SenderName = TEXT("Trader");
	Mail.RecipientCharacterId = 2001;
	Mail.Subject = TEXT("Delivery");
	Mail.Body = TEXT("Attached item");
	Mail.Status = EMMOClientMailStatus::Unread;
	Mail.SentAtMs = 10'000;
	Mail.ExpiresAtMs = 30'000;
	Mail.Revision = 1;
	FMMOClientMailItemAttachment Attachment;
	Attachment.AttachmentId = 1;
	Attachment.ItemInstanceId = 7101;
	Attachment.ItemDefinitionId = 602;
	Attachment.Quantity = 1;
	Mail.ItemAttachments.Add(Attachment);
	Mailbox.Messages.Add(Mail);
	TestTrue(TEXT("Mailbox applies"), Economy->ApplyMailboxSnapshot(Mailbox, Error));
	TestTrue(TEXT("Unread mail can produce mark-read intent"),
		Intents->RequestMailAction(EMMOClientMailAction::MarkRead,
			10001, 0, TEXT(""), TEXT(""), {}, 0, 0, 0, 0, Error));
	TestTrue(TEXT("Mail with attachment can produce claim intent"),
		Intents->RequestMailAction(EMMOClientMailAction::ClaimAttachments,
			10001, 0, TEXT(""), TEXT(""), {}, 0, 0, 0, 0, Error));
	TestFalse(TEXT("Mail with unclaimed attachment cannot be deleted"),
		Intents->RequestMailAction(EMMOClientMailAction::Delete,
			10001, 0, TEXT(""), TEXT(""), {}, 0, 0, 0, 0, Error));
	TestTrue(TEXT("Owned inventory item can be attached to outgoing mail"),
		Intents->RequestMailAction(EMMOClientMailAction::Send,
			0, 2002, TEXT("Subject"), TEXT("Body"), {7001}, 0, 0, 0, 0, Error));
	TestFalse(TEXT("Duplicate outgoing attachment is rejected"),
		Intents->RequestMailAction(EMMOClientMailAction::Send,
			0, 2002, TEXT("Subject"), TEXT("Body"), {7001, 7001}, 0, 0, 0, 0, Error));

	FMMOClientAuctionSearchState Search;
	Search.SearchId = 11001;
	Search.Query = TEXT("sword");
	Search.PageIndex = 0;
	Search.Revision = 5;
	FMMOClientAuctionListing OtherListing;
	OtherListing.ListingId = 12001;
	OtherListing.SellerCharacterId = 2002;
	OtherListing.SellerName = TEXT("Seller");
	OtherListing.ItemInstanceId = 7201;
	OtherListing.ItemDefinitionId = 603;
	OtherListing.Quantity = 1;
	OtherListing.CurrencyId = 1;
	OtherListing.StartingBid = 100;
	OtherListing.CurrentBid = 100;
	OtherListing.BuyoutPrice = 200;
	OtherListing.Status = EMMOClientAuctionListingStatus::Active;
	OtherListing.CreatedAtMs = 10'000;
	OtherListing.ExpiresAtMs = 30'000;
	OtherListing.Revision = 1;
	FMMOClientAuctionListing OwnListing = OtherListing;
	OwnListing.ListingId = 12002;
	OwnListing.SellerCharacterId = 2001;
	OwnListing.SellerName = TEXT("EconomyHero");
	OwnListing.ItemInstanceId = 7202;
	Search.Listings = {OtherListing, OwnListing};
	TestTrue(TEXT("Auction search applies"), Economy->ApplyAuctionSearch(Search, Error));
	TestTrue(TEXT("Bid above current price produces intent"),
		Intents->RequestAuctionAction(EMMOClientAuctionAction::Bid,
			12001, 0, 0, 0, 101, 0, TEXT(""), 0, Error));
	TestFalse(TEXT("Bid at current price is rejected"),
		Intents->RequestAuctionAction(EMMOClientAuctionAction::Bid,
			12001, 0, 0, 0, 100, 0, TEXT(""), 0, Error));
	TestTrue(TEXT("Other seller listing can be bought out"),
		Intents->RequestAuctionAction(EMMOClientAuctionAction::Buyout,
			12001, 0, 0, 0, 0, 0, TEXT(""), 0, Error));
	TestTrue(TEXT("Own active listing can be cancelled"),
		Intents->RequestAuctionAction(EMMOClientAuctionAction::CancelListing,
			12002, 0, 0, 0, 0, 0, TEXT(""), 0, Error));
	TestTrue(TEXT("Owned inventory item can produce listing intent"),
		Intents->RequestAuctionAction(EMMOClientAuctionAction::CreateListing,
			0, 7001, 2, 1, 100, 200, TEXT(""), 0, Error));
	FMMOClientEconomyPanelView EconomyView;
	TestTrue(TEXT("Economy panel combines trade, mailbox, and auction"),
		UMMOClientViewModelLibrary::BuildEconomyPanelView(
			Economy, 2001, EconomyView));
	TestTrue(TEXT("Economy panel exposes trade"), EconomyView.bHasTrade);
	TestTrue(TEXT("Economy panel exposes mailbox"), EconomyView.bHasMailbox);
	TestTrue(TEXT("Economy panel exposes auction search"), EconomyView.bHasAuctionSearch);

	GameInstance->Shutdown();
	GameInstance->RemoveFromRoot();
	return true;
}

#endif
