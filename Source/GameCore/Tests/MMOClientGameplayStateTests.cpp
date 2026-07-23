#include "Quest/QuestComponent.h"
#include "Skill/SkillComponent.h"
#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Equipment/EquipmentComponent.h"
#include "Inventory/InventoryComponent.h"
#include "MMO/MMOCombatStateSubsystem.h"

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
	Book.CasterEntityId = 3001;
	Book.Revision = 7;
	Book.ServerTimestampMs = 1'000;
	Book.RemainingSkillEnergy = 90;
	Book.LearnedSkills.Add({1001, 3, 10'000});
	Book.LearnedSkills.Add({1002, 1, 10'000});
	Book.Cooldowns.Add({1001, 50, 0, 1, 15'000, 0});
	Book.Cooldowns.Add({1002, 51, 1, 1, 0, 0});
	Skills->ApplyAuthoritativeSkillBook(Book);

	FMMOClientLearnedSkill Learned;
	TestTrue(TEXT("Learned skill is queryable"), Skills->FindLearnedSkill(1001, Learned));
	TestEqual(TEXT("Learned skill level is retained"), Learned.Level, 3);
	TestEqual(TEXT("Authoritative cooldown uses server time"),
		Skills->GetAuthoritativeCooldownRemaining(1001, 12'500), 2.5f);
	FMMOClientSkillCooldown ChargeState;
	TestTrue(TEXT("Snapshot charge state is queryable"),
		Skills->FindAuthoritativeSkillCooldown(1001, ChargeState));
	TestEqual(TEXT("Snapshot available charges are exact"),
		ChargeState.AvailableCharges, 0);
	FMMOClientAuthoritativeSkillReadiness Readiness =
		Skills->EvaluateAuthoritativeSkillReadiness(1001, 20, 12'500);
	TestFalse(TEXT("A zero-charge snapshot cannot be requested"),
		Readiness.bCanRequestCast);
	TestEqual(TEXT("A zero-charge snapshot reports its stable reason"),
		Readiness.FailureReason, FString(TEXT("skill_charges_empty")));
	Readiness = Skills->EvaluateAuthoritativeSkillReadiness(1002, 20, 12'500);
	TestTrue(TEXT("A ready snapshot charge can initially be requested"),
		Readiness.bCanRequestCast);
	Skills->ApplyAuthoritativeCooldownResult(1002, 18'000, 0, 3'000, -1);
	TestTrue(TEXT("The merged CMD3010 cooldown remains queryable"),
		Skills->FindAuthoritativeSkillCooldown(1002, ChargeState));
	TestEqual(TEXT("The merged query uses the newer CMD3010 ready time"),
		ChargeState.ReadyAtMs, static_cast<int64>(18'000));
	Readiness = Skills->EvaluateAuthoritativeSkillReadiness(1002, 20, 12'500);
	TestFalse(TEXT("CMD3010 cooldown blocks a duplicate local request"),
		Readiness.bCanRequestCast);
	TestEqual(TEXT("CMD3010 cooldown reports the stable blocker"),
		Readiness.FailureReason, FString(TEXT("skill_cooldown_active")));
	TestTrue(TEXT("Learned skill can be placed on the local action bar"),
		Skills->BindSkillToActionBar(0, 1001));
	TestFalse(TEXT("Negative action-bar slots are rejected"),
		Skills->BindSkillToActionBar(-1, 1001));
	TestFalse(TEXT("Slots beyond the 30-slot profile are rejected"),
		Skills->BindSkillToActionBar(USkillComponent::ActionBarSlotCount, 1001));
	TestTrue(TEXT("Rebinding a skill moves its unique binding"),
		Skills->BindSkillToActionBar(
			USkillComponent::ActionBarSlotCount - 1, 1001));
	FMMOClientActionBarSlot ActionBarSlot;
	TestFalse(TEXT("The previous duplicate binding is removed"),
		Skills->GetActionBarSlot(0, ActionBarSlot));
	TestTrue(TEXT("The rebound skill occupies the requested slot"),
		Skills->GetActionBarSlot(
			USkillComponent::ActionBarSlotCount - 1, ActionBarSlot));
	TestFalse(TEXT("Unknown skill cannot be placed while authority is active"),
		Skills->BindSkillToActionBar(1, 9999));
	TestFalse(TEXT("Local casting is blocked while authority is active"),
		Skills->TryCastSkill(TEXT("1001")));
	Skills->ApplyAuthoritativeSkillEnergy(25, 2'000, 5);
	TestEqual(TEXT("Runtime skill energy applies as an absolute value"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 25);
	Skills->ApplyAuthoritativeSkillEnergy(80, 3'000, 4);
	TestEqual(TEXT("Older runtime energy cannot overwrite a newer sequence"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 25);
	Skills->ApplyAuthoritativeSkillEnergy(77, 4'000, 5);
	TestEqual(TEXT("Recovery can exactly replace energy at its applied sequence"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 77);
	Skills->ApplyAuthoritativeCooldownResult(1001, 15'000, 0, 3'000, 5);
	TestEqual(TEXT("An older unsequenced cast result cannot regress recovered energy"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 77);
	FMMOClientRuntimeSkillCooldownState RuntimeCooldown;
	RuntimeCooldown.EventSequence = 6;
	RuntimeCooldown.SkillId = 1001;
	RuntimeCooldown.SkillLevel = 3;
	RuntimeCooldown.Source = {3001, EMMOClientEntityKind::Player};
	RuntimeCooldown.AvailableCharges = 1;
	RuntimeCooldown.MaximumCharges = 2;
	RuntimeCooldown.ReadyAtMs = 12'000;
	RuntimeCooldown.NextChargeAtMs = 15'000;
	RuntimeCooldown.GlobalReadyAtMs = 11'000;
	RuntimeCooldown.OccurredAtMs = 4'000;
	RuntimeCooldown.ServerTimestampMs = 4'500;
	TestTrue(TEXT("V2 runtime cooldown reaches the skill consumer"),
		Skills->ApplyAuthoritativeRuntimeCooldown(RuntimeCooldown));
	TestEqual(TEXT("V2 runtime cooldown exactly shortens an older snapshot"),
		Skills->GetAuthoritativeCooldownRemaining(1001, 10'000), 2.0f);
	TestEqual(TEXT("V2 runtime global cooldown replaces its baseline exactly"),
		Skills->GetAuthoritativeGlobalCooldownRemaining(10'000), 1.0f);
	TestTrue(TEXT("The runtime charge overlay replaces the snapshot"),
		Skills->FindAuthoritativeSkillCooldown(1001, ChargeState));
	TestEqual(TEXT("The runtime available charge is exact"),
		ChargeState.AvailableCharges, 1);
	TestEqual(TEXT("The runtime maximum charge is exact"),
		ChargeState.MaximumCharges, 2);
	Readiness = Skills->EvaluateAuthoritativeSkillReadiness(1001, 20, 12'500);
	TestTrue(TEXT("A ready partial-charge skill can be requested locally"),
		Readiness.bCanRequestCast);
	TestEqual(TEXT("The next charge countdown is projected"),
		Readiness.NextChargeRemainingSeconds, 2.5f);
	RuntimeCooldown.EventSequence = 7;
	RuntimeCooldown.AvailableCharges = 2;
	RuntimeCooldown.ReadyAtMs = 0;
	RuntimeCooldown.NextChargeAtMs = 0;
	RuntimeCooldown.GlobalReadyAtMs = 0;
	TestTrue(TEXT("V2 full recovery is accepted"),
		Skills->ApplyAuthoritativeRuntimeCooldown(RuntimeCooldown));
	TestEqual(TEXT("V2 full recovery clears the skill cooldown"),
		Skills->GetAuthoritativeCooldownRemaining(1001, 10'000), 0.0f);
	TestTrue(TEXT("The fully recovered charge state remains queryable"),
		Skills->FindAuthoritativeSkillCooldown(1001, ChargeState));
	TestEqual(TEXT("All runtime charges are restored exactly"),
		ChargeState.AvailableCharges, 2);
	Skills->ApplyAuthoritativeCooldownResult(1001, 30'000, 30'000, 5'000, 99);
	TestEqual(TEXT("CMD3010 cannot overwrite cooldown after V2 authority activates"),
		Skills->GetAuthoritativeCooldownRemaining(1001, 10'000), 0.0f);
	TestEqual(TEXT("CMD3010 cannot overwrite energy after V2 authority activates"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 77);
	RuntimeCooldown.EventSequence = 6;
	RuntimeCooldown.ReadyAtMs = 40'000;
	TestFalse(TEXT("An older runtime cooldown cannot overwrite a newer event"),
		Skills->ApplyAuthoritativeRuntimeCooldown(RuntimeCooldown));
	TestEqual(TEXT("Rejected runtime regression leaves cooldown unchanged"),
		Skills->GetAuthoritativeCooldownRemaining(1001, 10'000), 0.0f);
	FMMOClientSkillBook RefreshedBook = Book;
	RefreshedBook.Revision = 8;
	RefreshedBook.RemainingSkillEnergy = 99;
	RefreshedBook.Cooldowns[0].ReadyAtMs = 40'000;
	Skills->ApplyAuthoritativeSkillBook(RefreshedBook);
	TestEqual(TEXT("A later skill-book snapshot preserves newer V2 cooldown"),
		Skills->GetAuthoritativeCooldownRemaining(1001, 10'000), 0.0f);
	TestEqual(TEXT("A later skill-book snapshot preserves newer V2 energy"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 77);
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
	FMMOClientTargetSpec Target;
	Target.Kind = EMMOClientTargetKind::Entity;
	Target.Entity.EntityId = 5001;
	Target.Entity.Kind = EMMOClientEntityKind::Monster;
	FString Error;
	USkillComponent* PendingSkills = NewObject<USkillComponent>();
	TestFalse(TEXT("Cast is blocked until the authoritative skill book is ready"),
		PendingSkills->RequestAuthoritativeSkillCast(101, Target, Error));
	TestEqual(TEXT("Pending skill book has a stable rejection reason"),
		Error, FString(TEXT("skill_book_not_ready")));

	USkillComponent* Skills = NewObject<USkillComponent>();
	FMMOClientSkillBook Book;
	Book.CharacterId = 2001;
	Book.Revision = 1;
	Book.ServerTimestampMs = 1'000;
	Book.RemainingSkillEnergy = 100;
	Book.LearnedSkills.Add({101, 2, 1'000});
	Book.Cooldowns.Add({101, 0, 1, 1, 0, 0});
	Skills->ApplyAuthoritativeSkillBook(Book);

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
	Attributes->ApplyAuthoritativeHealthCurrent(25.0f);
	TestEqual(TEXT("Runtime health applies as an absolute value"),
		Attributes->GetCurrentHealth(), 25.0f);
	Attributes->ApplyAuthoritativeHealthCurrent(65.0f);
	TestEqual(TEXT("Healing can exactly raise authoritative health"),
		Attributes->GetCurrentHealth(), 65.0f);
	Attributes->ApplyAuthoritativeHealthCurrent(-1.0f);
	TestEqual(TEXT("Invalid health cannot overwrite authority"),
		Attributes->GetCurrentHealth(), 65.0f);

	UCombatComponent* Combat = NewObject<UCombatComponent>();
	Combat->SetAuthoritativeCombatMode(true);
	TestTrue(TEXT("Combat component exposes authoritative mode"), Combat->IsAuthoritativeCombatMode());
	TestFalse(TEXT("Local basic attack is blocked in authoritative mode"), Combat->BasicAttack());
	return true;
}

#endif
