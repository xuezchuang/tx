#include "MMO/MMOWorldInteractionStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UMMOWorldInteractionStateSubsystem* MakeWorldInteractionStateSubsystem()
	{
		UGameInstance* GameInstance = NewObject<UGameInstance>();
		return NewObject<UMMOWorldInteractionStateSubsystem>(GameInstance);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMONpcStateProjectionTest,
	"GameCore.MMO.World.NpcProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMONpcStateProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOWorldInteractionStateSubsystem* State = MakeWorldInteractionStateSubsystem();
	mmo::NpcInstanceState Npc;
	Npc.entity_id = mmo::EntityId{6001};
	Npc.definition_id = mmo::NpcId{501};
	Npc.world_position.map_id = mmo::MapId{1};
	Npc.world_position.zone_id = mmo::ZoneId{2};
	Npc.world_position.instance_id = mmo::WorldInstanceId{3};
	Npc.world_position.transform.position_centimeters = {10.0, 20.0, 30.0};
	Npc.world_position.transform.rotation = {0.0, 45.0, 0.0};
	Npc.interaction_enabled = true;
	Npc.revision = 2;
	FString Error;
	TestTrue(TEXT("NPC snapshot applies"), State->ApplyNpcSnapshot(Npc, Error));
	FMMOClientNpcInstance View;
	TestTrue(TEXT("NPC is queryable"), State->FindNpc(6001, View));
	TestEqual(TEXT("NPC map is retained"), View.MapId, static_cast<int64>(1));
	TestTrue(TEXT("NPC interaction flag is retained"), View.bInteractionEnabled);
	Npc.revision = 1;
	TestFalse(TEXT("Regressed NPC revision is rejected"), State->ApplyNpcSnapshot(Npc, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOLootStateProjectionTest,
	"GameCore.MMO.World.LootProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOLootStateProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOWorldInteractionStateSubsystem* State = MakeWorldInteractionStateSubsystem();
	mmo::LootInstanceState Loot;
	Loot.loot_instance_id = mmo::LootInstanceId{7001};
	Loot.loot_table_id = mmo::LootTableId{701};
	Loot.source = {mmo::EntityId{5001}, mmo::EntityKind::Monster};
	Loot.ownership = mmo::LootOwnership::Personal;
	Loot.eligible_characters.push_back(mmo::CharacterId{2001});
	Loot.created_at_ms = 10'000;
	Loot.expires_at_ms = 20'000;
	Loot.revision = 1;

	mmo::LootItemState Item;
	Item.loot_entry_instance_id = 1;
	Item.item_id = mmo::ItemId{601};
	Item.quantity = 2;
	Item.state = mmo::LootEntryState::Available;
	Item.reserved_for_character_id = mmo::CharacterId{2001};
	Loot.items.push_back(Item);

	mmo::LootCurrencyState Currency;
	Currency.loot_entry_instance_id = 2;
	Currency.currency_id = mmo::CurrencyId{1};
	Currency.amount = 50;
	Currency.state = mmo::LootEntryState::Available;
	Loot.currencies.push_back(Currency);

	FString Error;
	TestTrue(TEXT("Loot snapshot applies"), State->ApplyLootSnapshot(Loot, Error));
	TestEqual(TEXT("Eligible character sees claimable item"),
		State->GetClaimableLootItems(7001, 2001, 15'000).Num(), 1);
	TestEqual(TEXT("Ineligible character sees no claimable item"),
		State->GetClaimableLootItems(7001, 2002, 15'000).Num(), 0);
	TestEqual(TEXT("Eligible character sees claimable currency"),
		State->GetClaimableLootCurrencies(7001, 2001, 15'000).Num(), 1);
	TestTrue(TEXT("Loot expires on authoritative server timestamp"),
		State->IsLootExpired(7001, 20'000));
	TestEqual(TEXT("Expired loot exposes no claimable entries"),
		State->GetClaimableLootItems(7001, 2001, 20'000).Num(), 0);

	Loot.revision = 2;
	Loot.currencies[0].loot_entry_instance_id = 1;
	TestFalse(TEXT("Duplicate loot entry ids are rejected atomically"),
		State->ApplyLootSnapshot(Loot, Error));
	FMMOClientLootInstance View;
	TestTrue(TEXT("Previous valid loot remains after rejection"), State->FindLoot(7001, View));
	TestEqual(TEXT("Rejected loot does not replace prior revision"), View.Revision, static_cast<int64>(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOShopStateProjectionTest,
	"GameCore.MMO.World.ShopProjection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOShopStateProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOWorldInteractionStateSubsystem* State = MakeWorldInteractionStateSubsystem();
	mmo::ShopState Shop;
	Shop.shop_id = mmo::ShopId{801};
	Shop.offers.push_back({mmo::ShopOfferId{1}, 8, 30'000});
	Shop.revision = 3;
	FString Error;
	TestTrue(TEXT("Shop snapshot applies"), State->ApplyShopSnapshot(Shop, Error));
	FMMOClientShopState ShopView;
	TestTrue(TEXT("Shop is queryable"), State->FindShop(801, ShopView));
	TestEqual(TEXT("Remaining stock is retained"), ShopView.Offers[0].RemainingStock, 8);

	mmo::ShopPurchaseLedgerState Ledger;
	Ledger.character_id = mmo::CharacterId{2001};
	Ledger.revision = 4;
	Ledger.entries.push_back({mmo::ShopId{801}, mmo::ShopOfferId{1}, 2, 10'000, 50'000});
	TestTrue(TEXT("Purchase ledger applies"), State->ApplyShopPurchaseLedger(Ledger, Error));
	FMMOClientShopPurchaseLedger LedgerView;
	TestTrue(TEXT("Purchase ledger is queryable"),
		State->FindShopPurchaseLedger(2001, LedgerView));
	TestEqual(TEXT("Purchased quantity is retained"),
		LedgerView.Entries[0].PurchasedQuantity, 2);
	return true;
}

#endif
