#include "MMO/MMOClientViewModelLibrary.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "Misc/AutomationTest.h"
#include "Quest/QuestComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientViewModelProjectionTest,
	"GameClient.MMO.ViewModel.Projection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientViewModelProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UMMOWorldInteractionStateSubsystem* WorldState =
		NewObject<UMMOWorldInteractionStateSubsystem>(GameInstance);
	UMMOCombatStateSubsystem* CombatState = NewObject<UMMOCombatStateSubsystem>(GameInstance);
	FString Error;

	mmo::LootInstanceState Loot;
	Loot.loot_instance_id = mmo::LootInstanceId{9001};
	Loot.loot_table_id = mmo::LootTableId{701};
	Loot.source = {mmo::EntityId{5001}, mmo::EntityKind::Monster};
	Loot.ownership = mmo::LootOwnership::Personal;
	Loot.eligible_characters.push_back(mmo::CharacterId{2001});
	Loot.items.push_back({1, mmo::ItemId{601}, 1,
		mmo::LootEntryState::Available, mmo::CharacterId{2001}});
	Loot.created_at_ms = 10'000;
	Loot.expires_at_ms = 20'000;
	Loot.revision = 1;
	TestTrue(TEXT("Loot fixture applies"), WorldState->ApplyLootSnapshot(Loot, Error));

	FMMOClientLootPanelView LootView;
	TestTrue(TEXT("Loot panel view builds"), UMMOClientViewModelLibrary::BuildLootPanelView(
		WorldState, 9001, 2001, 15'000, LootView));
	TestTrue(TEXT("Loot panel marks eligible character"), LootView.bEligible);
	TestFalse(TEXT("Loot panel is not expired before deadline"), LootView.bExpired);
	TestEqual(TEXT("Loot panel contains claimable item"), LootView.ClaimableItems.Num(), 1);

	mmo::ShopState Shop;
	Shop.shop_id = mmo::ShopId{801};
	Shop.offers.push_back({mmo::ShopOfferId{1}, 8, 30'000});
	Shop.revision = 3;
	TestTrue(TEXT("Shop fixture applies"), WorldState->ApplyShopSnapshot(Shop, Error));
	mmo::ShopPurchaseLedgerState Ledger;
	Ledger.character_id = mmo::CharacterId{2001};
	Ledger.revision = 4;
	Ledger.entries.push_back({mmo::ShopId{801}, mmo::ShopOfferId{1}, 2, 10'000, 50'000});
	TestTrue(TEXT("Ledger fixture applies"), WorldState->ApplyShopPurchaseLedger(Ledger, Error));

	FMMOClientShopPanelView ShopView;
	TestTrue(TEXT("Shop panel view builds"), UMMOClientViewModelLibrary::BuildShopPanelView(
		WorldState, 801, 2001, ShopView));
	TestEqual(TEXT("Shop panel merges purchased quantity"),
		ShopView.Offers[0].PurchasedQuantity, 2);
	TestEqual(TEXT("Shop panel exposes purchase reset timestamp"),
		ShopView.Offers[0].PurchaseLimitResetsAtMs, static_cast<int64>(50'000));

	UQuestComponent* Quests = NewObject<UQuestComponent>();
	FMMOClientQuestJournal Journal;
	Journal.CharacterId = 2001;
	Journal.Revision = 5;
	FMMOClientQuestState Quest;
	Quest.QuestId = 301;
	Quest.Status = EMMOClientQuestStatus::Active;
	Quest.Revision = 1;
	Journal.ActiveQuests.Add(Quest);
	Quests->ApplyAuthoritativeQuestJournal(Journal);
	FMMOClientQuestTrackerView QuestView;
	TestTrue(TEXT("Quest tracker view builds"),
		UMMOClientViewModelLibrary::BuildQuestTrackerView(Quests, QuestView));
	TestEqual(TEXT("Quest tracker exposes active quest"), QuestView.ActiveQuests.Num(), 1);

	mmo::DamageEvent Damage;
	Damage.result.source = {mmo::EntityId{2001}, mmo::EntityKind::Player};
	Damage.result.target = {mmo::EntityId{5001}, mmo::EntityKind::Monster};
	Damage.result.damage_type = mmo::DamageType::Physical;
	Damage.result.hit_outcome = mmo::HitOutcome::Hit;
	Damage.result.attempted_amount = 10.0;
	Damage.result.effective_amount = 10.0;
	Damage.result.target_health_after = 90.0;
	Damage.event_sequence = 1;
	TestTrue(TEXT("First combat feed fixture applies"), CombatState->ApplyDamageEvent(Damage, Error));
	Damage.event_sequence = 2;
	Damage.result.target_health_after = 80.0;
	TestTrue(TEXT("Second combat feed fixture applies"), CombatState->ApplyDamageEvent(Damage, Error));
	FMMOClientCombatLogView CombatView;
	UMMOClientViewModelLibrary::BuildCombatLogView(CombatState, 1, CombatView);
	TestEqual(TEXT("Combat log view respects requested tail size"), CombatView.Entries.Num(), 1);
	TestEqual(TEXT("Combat log view retains newest entry"),
		CombatView.Entries[0].EventSequence, static_cast<int64>(2));
	return true;
}

#endif
