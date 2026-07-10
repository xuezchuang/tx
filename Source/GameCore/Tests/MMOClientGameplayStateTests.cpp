#include "Quest/QuestComponent.h"
#include "Skill/SkillComponent.h"
#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Equipment/EquipmentComponent.h"
#include "Inventory/InventoryComponent.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientSkillStateTest,
	"GameCore.MMO.ClientLogic.SkillBook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientSkillStateTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	USkillComponent* Skills = NewObject<USkillComponent>();
	FMMOClientSkillBook Book;
	Book.CharacterId = 2001;
	Book.Revision = 7;
	Book.LearnedSkills.Add({1001, 3, 10'000});
	Book.Cooldowns.Add({1001, 50, 0, 1, 15'000, 0});
	Skills->ApplyAuthoritativeSkillBook(Book);

	FMMOClientLearnedSkill Learned;
	TestTrue(TEXT("Learned skill is queryable"), Skills->FindLearnedSkill(1001, Learned));
	TestEqual(TEXT("Learned skill level is retained"), Learned.Level, 3);
	TestEqual(TEXT("Authoritative cooldown uses server time"),
		Skills->GetAuthoritativeCooldownRemaining(1001, 12'500), 2.5f);
	TestTrue(TEXT("Learned skill can be placed on the local action bar"),
		Skills->BindSkillToActionBar(0, 1001));
	TestFalse(TEXT("Unknown skill cannot be placed while authority is active"),
		Skills->BindSkillToActionBar(1, 9999));
	TestFalse(TEXT("Local casting is blocked while authority is active"),
		Skills->TryCastSkill(TEXT("1001")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientQuestStateTest,
	"GameCore.MMO.ClientLogic.QuestJournal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientQuestStateTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UQuestComponent* Quests = NewObject<UQuestComponent>();
	FMMOClientQuestJournal Journal;
	Journal.CharacterId = 2001;
	Journal.Revision = 9;
	FMMOClientQuestState Quest;
	Quest.QuestId = 3001;
	Quest.Status = EMMOClientQuestStatus::Active;
	Quest.Revision = 4;
	Quest.Objectives.Add({1, 3, 10, false, 0});
	Journal.ActiveQuests.Add(Quest);
	Quests->ApplyAuthoritativeQuestJournal(Journal);

	FMMOClientQuestState Found;
	TestTrue(TEXT("Authoritative quest is queryable"), Quests->FindAuthoritativeQuest(3001, Found));
	TestEqual(TEXT("Objective progress is retained"), Found.Objectives[0].CurrentCount, 3);
	TestFalse(TEXT("Local quest acceptance is blocked while authority is active"),
		Quests->AcceptQuest(TEXT("3001")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientSkillCastIntentTest,
	"GameCore.MMO.ClientLogic.SkillCastIntent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientSkillCastIntentTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	USkillComponent* Skills = NewObject<USkillComponent>();
	FMMOClientSkillBook Book;
	Book.CharacterId = 2001;
	Book.Revision = 1;
	Book.LearnedSkills.Add({101, 2, 1'000});
	Skills->ApplyAuthoritativeSkillBook(Book);

	FMMOClientTargetSpec Target;
	Target.Kind = EMMOClientTargetKind::Entity;
	Target.Entity.EntityId = 5001;
	Target.Entity.Kind = EMMOClientEntityKind::Monster;
	FString Error;
	TestTrue(TEXT("Learned skill produces a server intent"),
		Skills->RequestAuthoritativeSkillCast(101, Target, Error));
	TestFalse(TEXT("Unknown skill does not produce an intent"),
		Skills->RequestAuthoritativeSkillCast(999, Target, Error));
	Target.Entity = FMMOClientEntityRef{};
	TestFalse(TEXT("Invalid entity target does not produce an intent"),
		Skills->RequestAuthoritativeSkillCast(101, Target, Error));

	FMMOClientSkillCastState Cast;
	Cast.EventSequence = 1;
	Cast.CastId = 7101;
	Cast.SkillId = 101;
	Cast.Phase = EMMOClientSkillCastPhase::Casting;
	Cast.StartedAtMs = 10'000;
	Cast.CompletesAtMs = 12'000;
	Skills->ApplyAuthoritativeSkillCastState(Cast);
	TestTrue(TEXT("Casting phase is active"), Skills->IsAuthoritativeSkillCastActive());
	TestEqual(TEXT("Cast progress uses authoritative timestamps"),
		Skills->GetAuthoritativeSkillCastProgress(11'000), 0.5f);
	Cast.EventSequence = 2;
	Cast.Phase = EMMOClientSkillCastPhase::Completed;
	Skills->ApplyAuthoritativeSkillCastState(Cast);
	TestFalse(TEXT("Completed cast is no longer active"), Skills->IsAuthoritativeSkillCastActive());
	TestEqual(TEXT("Completed cast reports full progress"),
		Skills->GetAuthoritativeSkillCastProgress(12'000), 1.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientAuthorityGuardsTest,
	"GameCore.MMO.ClientLogic.AuthorityGuards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientAuthorityGuardsTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UInventoryComponent* Inventory = NewObject<UInventoryComponent>();
	FMMOClientInventoryContainer Container;
	Container.ContainerId = 8001;
	Container.Capacity = 20;
	Inventory->ApplyAuthoritativeInventory({Container});
	TestFalse(TEXT("Local inventory mutation is blocked"), Inventory->AddItem(TEXT("601"), 1));

	UEquipmentComponent* Equipment = NewObject<UEquipmentComponent>();
	Equipment->ApplyAuthoritativeEquipment({}, {});
	TestFalse(TEXT("Local equipment mutation is blocked"),
		Equipment->EquipItem(TEXT("601"), Inventory));

	UAttributeComponent* Attributes = NewObject<UAttributeComponent>();
	Attributes->ApplyAuthoritativeProgression(18, 100);
	Attributes->AddExperience(50);
	TestEqual(TEXT("Local experience mutation is blocked"), Attributes->GetExperience(), 100);
	FAttributeSnapshot LocalSnapshot;
	LocalSnapshot.Level = 2;
	Attributes->ApplySnapshot(LocalSnapshot);
	TestEqual(TEXT("Local attribute snapshot is blocked"), Attributes->GetLevel(), 18);

	TArray<FMMOClientResourcePool> Resources;
	FMMOClientResourcePool Health;
	Health.Type = EMMOClientResourceType::Health;
	Health.Current = 40.0;
	Health.Maximum = 100.0;
	Resources.Add(Health);
	Attributes->ApplyAuthoritativeCombatSnapshot({}, Resources, false);
	Attributes->ApplyDamage(10.0f, nullptr);
	TestEqual(TEXT("Local damage is blocked by authoritative combat state"),
		Attributes->GetCurrentHealth(), 40.0f);
	Attributes->ReviveFull();
	TestEqual(TEXT("Local revive is blocked by authoritative combat state"),
		Attributes->GetCurrentHealth(), 40.0f);

	UCombatComponent* Combat = NewObject<UCombatComponent>();
	Combat->SetAuthoritativeCombatMode(true);
	TestTrue(TEXT("Combat component exposes authoritative mode"), Combat->IsAuthoritativeCombatMode());
	TestFalse(TEXT("Local basic attack is blocked in authoritative mode"), Combat->BasicAttack());
	return true;
}

#endif
