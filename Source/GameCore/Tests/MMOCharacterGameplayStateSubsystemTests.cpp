#include "MMO/MMOCharacterGameplayStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/Domain/SkillWireProtocol.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UMMOCharacterGameplayStateSubsystem* MakeCharacterGameplayStateSubsystem()
	{
		UGameInstance* GameInstance = NewObject<UGameInstance>();
		return NewObject<UMMOCharacterGameplayStateSubsystem>(GameInstance);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOCharacterSkillAggregateTest,
	"GameCore.MMO.CharacterGameplay.SkillAggregates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOCharacterSkillAggregateTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCharacterGameplayStateSubsystem* State = MakeCharacterGameplayStateSubsystem();
	FString Error;
	mmo::SkillBookState SkillBook;
	SkillBook.character_id = mmo::CharacterId{2001};
	SkillBook.revision = 2;
	SkillBook.learned_skills.push_back({mmo::SkillId{101}, 3, 1'000});
	TestTrue(TEXT("Skill book applies"), State->ApplySkillBook(SkillBook, Error));

	mmo::SkillCooldownCollectionState Cooldowns;
	Cooldowns.character_id = SkillBook.character_id;
	Cooldowns.revision = 3;
	Cooldowns.global_ready_at_ms = 8'000;
	Cooldowns.cooldowns.push_back({mmo::SkillId{101}, mmo::CooldownGroupId{5},
		1, 2, 10'000, 9'000});
	TestTrue(TEXT("Cooldown collection applies"), State->ApplySkillCooldowns(Cooldowns, Error));
	FMMOClientSkillBook View = State->GetSkillBook();
	TestEqual(TEXT("Skill book revision is retained"), View.Revision, static_cast<int64>(2));
	TestEqual(TEXT("Independent cooldown revision is retained"),
		View.CooldownRevision, static_cast<int64>(3));
	TestEqual(TEXT("Learned skill and cooldown are merged"), View.Cooldowns.Num(), 1);
	TestEqual(TEXT("Global recovery is retained with cooldowns"),
		View.GlobalCooldownReadyAtMs, static_cast<int64>(8'000));
	SkillBook.revision = 3;
	TestTrue(TEXT("Newer skill book applies without dropping cooldown state"),
		State->ApplySkillBook(SkillBook, Error));
	TestEqual(TEXT("Skill-book merge retains global recovery"),
		State->GetSkillBook().GlobalCooldownReadyAtMs, static_cast<int64>(8'000));

	Cooldowns.revision = 4;
	Cooldowns.cooldowns[0].skill_id = mmo::SkillId{999};
	TestFalse(TEXT("Cooldown for unlearned skill is rejected"),
		State->ApplySkillCooldowns(Cooldowns, Error));
	TestEqual(TEXT("Rejected cooldown does not replace aggregate"),
		State->GetSkillBook().CooldownRevision, static_cast<int64>(3));
	SkillBook.revision = 1;
	TestFalse(TEXT("Regressed skill book is rejected"), State->ApplySkillBook(SkillBook, Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOCharacterQuestAggregateTest,
	"GameCore.MMO.CharacterGameplay.QuestAggregate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOCharacterQuestAggregateTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCharacterGameplayStateSubsystem* State = MakeCharacterGameplayStateSubsystem();
	FString Error;
	mmo::QuestJournalState Journal;
	Journal.character_id = mmo::CharacterId{2001};
	Journal.revision = 5;
	mmo::QuestState Quest;
	Quest.quest_id = mmo::QuestId{301};
	Quest.status = mmo::QuestStatus::Active;
	Quest.accepted_at_ms = 1'000;
	Quest.revision = 2;
	Quest.objectives.push_back({1, 3, 10, false, 0});
	Journal.active_quests.push_back(Quest);
	Journal.completion_history.push_back({mmo::QuestId{201}, 2, 100, 200, 0});
	TestTrue(TEXT("Quest journal applies"), State->ApplyQuestJournal(Journal, Error));
	FMMOClientQuestJournal View = State->GetQuestJournal();
	TestEqual(TEXT("Quest objective progress is retained"),
		View.ActiveQuests[0].Objectives[0].CurrentCount, 3);
	TestEqual(TEXT("Quest completion history is retained"),
		View.CompletionHistory[0].CompletionCount, 2);

	Journal.revision = 6;
	Journal.active_quests[0].objectives[0].current_count = 11;
	TestFalse(TEXT("Objective progress above requirement is rejected"),
		State->ApplyQuestJournal(Journal, Error));
	TestEqual(TEXT("Rejected journal does not replace prior revision"),
		State->GetQuestJournal().Revision, static_cast<int64>(5));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOCharacterSkillBookSnapshotTest,
	"GameCore.MMO.CharacterGameplay.SkillBookSnapshot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOCharacterSkillBookSnapshotTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOCharacterGameplayStateSubsystem* State = MakeCharacterGameplayStateSubsystem();
	FString Error;
	mmo::skill_wire::SkillBookWireResult Snapshot;
	Snapshot.code = mmo::skill_wire::SkillBookResultCode::Success;
	Snapshot.request_id = mmo::RequestId{1};
	Snapshot.catalog_fingerprint = 12345;
	Snapshot.character_id = mmo::CharacterId{2001};
	Snapshot.caster_entity_id = mmo::EntityId{3001};
	Snapshot.skill_book_revision = 2;
	Snapshot.cooldown_revision = 3;
	Snapshot.server_timestamp_ms = 10'000;
	Snapshot.global_ready_at_ms = 11'500;
	Snapshot.remaining_skill_energy = 80;
	Snapshot.learned_skills.push_back({mmo::SkillId{11102}, 1, 9'000});
	Snapshot.cooldowns.push_back({mmo::SkillId{11102}, {}, 0, 1, 40'000, 0});
	TestFalse(TEXT("Another character's snapshot is rejected before commit"),
		State->ApplySkillBookSnapshot(
			Snapshot, 12345, 2002, 3001, Error));
	TestFalse(TEXT("Identity rejection leaves the aggregate empty"),
		State->HasSkillBook());
	TestTrue(TEXT("Matching atomic skill snapshot applies"),
		State->ApplySkillBookSnapshot(
			Snapshot, 12345, 2001, 3001, Error));
	const FMMOClientSkillBook View = State->GetSkillBook();
	TestEqual(TEXT("Snapshot entity is retained"), View.CasterEntityId,
		static_cast<int64>(3001));
	TestEqual(TEXT("Snapshot catalog fingerprint is retained"),
		View.CatalogFingerprint, static_cast<int64>(12345));
	TestEqual(TEXT("Snapshot cooldown revision is retained"),
		View.CooldownRevision, static_cast<int64>(3));
	TestEqual(TEXT("Snapshot skill energy is retained"),
		View.RemainingSkillEnergy, 80);

	Snapshot.cooldown_revision = 2;
	TestFalse(TEXT("Regressed atomic cooldown revision is rejected"),
		State->ApplySkillBookSnapshot(
			Snapshot, 12345, 2001, 3001, Error));
	Snapshot.cooldown_revision = 4;
	TestFalse(TEXT("Catalog mismatch is rejected before commit"),
		State->ApplySkillBookSnapshot(
			Snapshot, 54321, 2001, 3001, Error));
	TestEqual(TEXT("Rejected snapshots preserve the previous aggregate"),
		State->GetSkillBook().CooldownRevision, static_cast<int64>(3));
	return true;
}

#endif
