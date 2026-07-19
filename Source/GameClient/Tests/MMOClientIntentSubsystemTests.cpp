#include "MMO/MMOClientIntentSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "MMO/Runtime/MMOClientBusinessSubsystem.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "MMO/Runtime/MMOClientCommandSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FIntentTestContext
	{
		UGameInstance* GameInstance = nullptr;
		UMMOClientStateSubsystem* ClientState = nullptr;
		UMMOWorldInteractionStateSubsystem* WorldState = nullptr;
		UMMOClientIntentSubsystem* Intents = nullptr;
		UMMOClientCommandSubsystem* Commands = nullptr;
		UMMOClientBusinessSubsystem* Runtime = nullptr;

		~FIntentTestContext()
		{
			if (GameInstance)
			{
				GameInstance->Shutdown();
				GameInstance->RemoveFromRoot();
			}
		}
	};

	bool InitializeIntentTestContext(FIntentTestContext& Context, FString& OutError)
	{
		Context.GameInstance = NewObject<UGameInstance>();
		Context.GameInstance->AddToRoot();
		Context.GameInstance->Init();
		Context.ClientState = Context.GameInstance->GetSubsystem<UMMOClientStateSubsystem>();
		Context.WorldState = Context.GameInstance->GetSubsystem<UMMOWorldInteractionStateSubsystem>();
		Context.Intents = Context.GameInstance->GetSubsystem<UMMOClientIntentSubsystem>();
		Context.Commands = Context.GameInstance->GetSubsystem<UMMOClientCommandSubsystem>();
		Context.Runtime = Context.GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>();
		if (!Context.ClientState || !Context.WorldState || !Context.Intents
			|| !Context.Commands || !Context.Runtime)
		{
			OutError = TEXT("required_test_subsystem_missing");
			return false;
		}
		if (!Context.Runtime->SetRuntimeMode(
				EMMOClientRuntimeMode::Standalone, OutError)
			|| !Context.Runtime->NotifyAuthenticationStarted(OutError)
			|| !Context.Runtime->NotifyAccountAuthenticated(1001, OutError)
			|| !Context.Runtime->BeginWorldEntry(2001, 1, OutError)
			|| !Context.Runtime->NotifyWorldReady(3001, OutError))
		{
			return false;
		}

		mmo::CharacterBootstrapSnapshot Snapshot;
		Snapshot.account_id = mmo::AccountId{1001};
		Snapshot.character_id = mmo::CharacterId{2001};
		Snapshot.entity_id = mmo::EntityId{3001};
		Snapshot.character_name = "IntentHero";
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
		if (!Context.ClientState->ApplyCharacterBootstrap(Bootstrap, OutError)) return false;

		mmo::NpcInstanceState Npc;
		Npc.entity_id = mmo::EntityId{6001};
		Npc.definition_id = mmo::NpcId{501};
		Npc.interaction_enabled = true;
		Npc.revision = 1;
		if (!Context.WorldState->ApplyNpcSnapshot(Npc, OutError)) return false;

		mmo::LootInstanceState Loot;
		Loot.loot_instance_id = mmo::LootInstanceId{9001};
		Loot.loot_table_id = mmo::LootTableId{701};
		Loot.source = {mmo::EntityId{5001}, mmo::EntityKind::Monster};
		Loot.ownership = mmo::LootOwnership::Personal;
		Loot.eligible_characters.push_back(mmo::CharacterId{2001});
		Loot.created_at_ms = 10'000;
		Loot.expires_at_ms = 20'000;
		Loot.revision = 1;
		Loot.items.push_back({1, mmo::ItemId{602}, 1,
			mmo::LootEntryState::Available, mmo::CharacterId{2001}});
		if (!Context.WorldState->ApplyLootSnapshot(Loot, OutError)) return false;

		mmo::ShopState Shop;
		Shop.shop_id = mmo::ShopId{801};
		Shop.offers.push_back({mmo::ShopOfferId{1}, 8, 0});
		Shop.revision = 1;
		if (!Context.WorldState->ApplyShopSnapshot(Shop, OutError)) return false;

		const FMMOClientCommandHandler AcceptHandler =
			FMMOClientCommandHandler::CreateLambda(
				[](const FMMOClientCommandEnvelope&, FMMOClientError&)
				{
					return EMMOClientCommandDispatchResult::AwaitingServer;
				});
		const auto Register = [&](FName FeatureId, FName CommandType,
			const UScriptStruct* PayloadType)
		{
			return Context.Commands->RegisterCommandHandler(
				FeatureId, CommandType, PayloadType, Context.GameInstance,
				AcceptHandler, OutError);
		};
		return Register(FMMOClientFeatureIds::World,
				FMMOClientCommandNames::InteractNpc,
				FMMOClientNpcInteractionIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::World,
				FMMOClientCommandNames::OpenLoot,
				FMMOClientOpenLootIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::World,
				FMMOClientCommandNames::ClaimLoot,
				FMMOClientClaimLootIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Economy,
				FMMOClientCommandNames::BuyShopOffer,
				FMMOClientBuyShopOfferIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Economy,
				FMMOClientCommandNames::SellItem,
				FMMOClientSellItemIntent::StaticStruct())
			&& Register(FMMOClientFeatureIds::Gameplay,
				FMMOClientCommandNames::MutateQuest,
				FMMOClientQuestMutationIntent::StaticStruct());
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientIntentValidationTest,
	"GameClient.MMO.Intent.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientIntentValidationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FIntentTestContext Context;
	FString Error;
	if (!TestTrue(TEXT("Intent test context initializes"),
		InitializeIntentTestContext(Context, Error))) return false;

	TestTrue(TEXT("Interactable authoritative NPC produces an intent"),
		Context.Intents->RequestNpcInteraction(6001, Error));
	TestFalse(TEXT("Unknown NPC is rejected"),
		Context.Intents->RequestNpcInteraction(6999, Error));

	TestTrue(TEXT("Eligible unexpired loot can be opened"),
		Context.Intents->RequestOpenLoot(9001, 15'000, Error));
	TestTrue(TEXT("Claimable entry produces a loot intent"),
		Context.Intents->RequestClaimLoot(9001, {1}, 15'000, Error));
	TestFalse(TEXT("Duplicate claim entries are rejected"),
		Context.Intents->RequestClaimLoot(9001, {1, 1}, 15'000, Error));
	TestFalse(TEXT("Expired loot cannot be opened"),
		Context.Intents->RequestOpenLoot(9001, 20'000, Error));

	TestTrue(TEXT("Known in-stock offer produces a purchase intent"),
		Context.Intents->RequestBuyShopOffer(6001, 801, 1, 3, Error));
	TestFalse(TEXT("Purchase above known stock is rejected"),
		Context.Intents->RequestBuyShopOffer(6001, 801, 1, 9, Error));
	TestTrue(TEXT("Owned stack can produce a sell intent"),
		Context.Intents->RequestSellItem(6001, 7001, 2, Error));
	TestFalse(TEXT("Sell quantity above stack is rejected"),
		Context.Intents->RequestSellItem(6001, 7001, 4, Error));

	TestTrue(TEXT("NPC quest acceptance produces an intent"),
		Context.Intents->RequestQuestMutation(301,
			EMMOClientQuestMutationAction::Accept, 6001, Error));
	TestFalse(TEXT("Quest acceptance without NPC is rejected"),
		Context.Intents->RequestQuestMutation(301,
			EMMOClientQuestMutationAction::Accept, 0, Error));
	TestTrue(TEXT("Quest abandonment does not require an NPC"),
		Context.Intents->RequestQuestMutation(301,
			EMMOClientQuestMutationAction::Abandon, 0, Error));
	TestTrue(TEXT("Accepted intents expose a tracked client operation"),
		Context.Intents->GetLastAcceptedOperationId() > 0);
	return true;
}

#endif
