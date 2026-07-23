#include "MMO/MMOCharacterGameplayStateSubsystem.h"

#include "MMO/Domain/SkillWireProtocol.h"

namespace
{
	bool ToGameplayInt64(const std::uint64_t Value, int64& OutValue)
	{
		if (Value > static_cast<std::uint64_t>(MAX_int64)) return false;
		OutValue = static_cast<int64>(Value);
		return true;
	}

	bool BuildSkillBook(const mmo::SkillBookState& Source,
		FMMOClientSkillBook& OutValue, FString& OutError)
	{
		if (!Source.character_id.isValid() || Source.revision == 0
			|| !ToGameplayInt64(Source.character_id.value, OutValue.CharacterId)
			|| !ToGameplayInt64(Source.revision, OutValue.Revision))
		{
			OutError = TEXT("skill_book_identity_or_revision_invalid");
			return false;
		}
		TSet<std::uint32_t> SkillIds;
		for (const mmo::LearnedSkillState& Skill : Source.learned_skills)
		{
			if (!Skill.skill_id.isValid() || Skill.level == 0 || Skill.learned_at_ms < 0
				|| SkillIds.Contains(Skill.skill_id.value))
			{
				OutError = TEXT("learned_skill_invalid");
				return false;
			}
			SkillIds.Add(Skill.skill_id.value);
			FMMOClientLearnedSkill View;
			View.SkillId = Skill.skill_id.value;
			View.Level = Skill.level;
			View.LearnedAtMs = Skill.learned_at_ms;
			OutValue.LearnedSkills.Add(View);
		}
		return true;
	}

	bool BuildCooldowns(const mmo::SkillCooldownCollectionState& Source,
		TArray<FMMOClientSkillCooldown>& OutCooldowns, int64& OutCharacterId,
		int64& OutRevision, int64& OutGlobalReadyAtMs, FString& OutError)
	{
		if (!Source.character_id.isValid() || Source.revision == 0
			|| Source.global_ready_at_ms < 0
			|| !ToGameplayInt64(Source.character_id.value, OutCharacterId)
			|| !ToGameplayInt64(Source.revision, OutRevision))
		{
			OutError = TEXT("skill_cooldown_identity_or_revision_invalid");
			return false;
		}
		OutGlobalReadyAtMs = Source.global_ready_at_ms;
		TSet<std::uint32_t> SkillIds;
		for (const mmo::SkillCooldownState& Cooldown : Source.cooldowns)
		{
			if (!Cooldown.skill_id.isValid() || Cooldown.maximum_charges == 0
				|| Cooldown.available_charges > Cooldown.maximum_charges
				|| Cooldown.ready_at_ms < 0 || Cooldown.next_charge_at_ms < 0
				|| SkillIds.Contains(Cooldown.skill_id.value))
			{
				OutError = TEXT("skill_cooldown_invalid");
				return false;
			}
			SkillIds.Add(Cooldown.skill_id.value);
			FMMOClientSkillCooldown View;
			View.SkillId = Cooldown.skill_id.value;
			View.CooldownGroupId = Cooldown.cooldown_group_id.value;
			View.AvailableCharges = Cooldown.available_charges;
			View.MaximumCharges = Cooldown.maximum_charges;
			View.ReadyAtMs = Cooldown.ready_at_ms;
			View.NextChargeAtMs = Cooldown.next_charge_at_ms;
			OutCooldowns.Add(View);
		}
		return true;
	}

	bool BuildQuestJournal(const mmo::QuestJournalState& Source,
		FMMOClientQuestJournal& OutValue, FString& OutError)
	{
		if (!Source.character_id.isValid() || Source.revision == 0
			|| !ToGameplayInt64(Source.character_id.value, OutValue.CharacterId)
			|| !ToGameplayInt64(Source.revision, OutValue.Revision))
		{
			OutError = TEXT("quest_journal_identity_or_revision_invalid");
			return false;
		}
		TSet<std::uint32_t> ActiveQuestIds;
		for (const mmo::QuestState& Quest : Source.active_quests)
		{
			if (!Quest.quest_id.isValid() || Quest.revision == 0
				|| Quest.accepted_at_ms < 0 || Quest.expires_at_ms < 0
				|| Quest.ready_to_turn_in_at_ms < 0
				|| static_cast<std::uint8_t>(Quest.status)
					> static_cast<std::uint8_t>(mmo::QuestStatus::Expired)
				|| ActiveQuestIds.Contains(Quest.quest_id.value))
			{
				OutError = TEXT("quest_state_invalid");
				return false;
			}
			ActiveQuestIds.Add(Quest.quest_id.value);
			FMMOClientQuestState View;
			View.QuestId = Quest.quest_id.value;
			View.Status = static_cast<EMMOClientQuestStatus>(Quest.status);
			View.AcceptedAtMs = Quest.accepted_at_ms;
			View.ExpiresAtMs = Quest.expires_at_ms;
			View.ReadyToTurnInAtMs = Quest.ready_to_turn_in_at_ms;
			if (!ToGameplayInt64(Quest.revision, View.Revision))
			{
				OutError = TEXT("quest_revision_out_of_client_range");
				return false;
			}
			TSet<std::uint16_t> ObjectiveIds;
			for (const mmo::QuestObjectiveProgressState& Objective : Quest.objectives)
			{
				if (Objective.objective_id == 0 || Objective.required_count == 0
					|| Objective.current_count > Objective.required_count
					|| Objective.completed_at_ms < 0
					|| ObjectiveIds.Contains(Objective.objective_id))
				{
					OutError = TEXT("quest_objective_progress_invalid");
					return false;
				}
				ObjectiveIds.Add(Objective.objective_id);
				FMMOClientQuestObjectiveProgress ObjectiveView;
				ObjectiveView.ObjectiveId = Objective.objective_id;
				if (Objective.current_count > static_cast<std::uint32_t>(MAX_int32)
					|| Objective.required_count > static_cast<std::uint32_t>(MAX_int32))
				{
					OutError = TEXT("quest_objective_count_out_of_client_range");
					return false;
				}
				ObjectiveView.CurrentCount = static_cast<int32>(Objective.current_count);
				ObjectiveView.RequiredCount = static_cast<int32>(Objective.required_count);
				ObjectiveView.bCompleted = Objective.completed;
				ObjectiveView.CompletedAtMs = Objective.completed_at_ms;
				View.Objectives.Add(ObjectiveView);
			}
			OutValue.ActiveQuests.Add(View);
		}

		TSet<std::uint32_t> CompletionQuestIds;
		for (const mmo::QuestCompletionState& Completion : Source.completion_history)
		{
			if (!Completion.quest_id.isValid() || Completion.completion_count == 0
				|| Completion.completion_count > static_cast<std::uint32_t>(MAX_int32)
				|| Completion.first_completed_at_ms < 0 || Completion.last_completed_at_ms < 0
				|| Completion.next_available_at_ms < 0
				|| (Completion.first_completed_at_ms != 0 && Completion.last_completed_at_ms != 0
					&& Completion.last_completed_at_ms < Completion.first_completed_at_ms)
				|| CompletionQuestIds.Contains(Completion.quest_id.value))
			{
				OutError = TEXT("quest_completion_invalid");
				return false;
			}
			CompletionQuestIds.Add(Completion.quest_id.value);
			FMMOClientQuestCompletion View;
			View.QuestId = Completion.quest_id.value;
			View.CompletionCount = static_cast<int32>(Completion.completion_count);
			View.FirstCompletedAtMs = Completion.first_completed_at_ms;
			View.LastCompletedAtMs = Completion.last_completed_at_ms;
			View.NextAvailableAtMs = Completion.next_available_at_ms;
			OutValue.CompletionHistory.Add(View);
		}
		return true;
	}
}

void UMMOCharacterGameplayStateSubsystem::Deinitialize()
{
	ClearAuthoritativeGameplayState();
	Super::Deinitialize();
}

bool UMMOCharacterGameplayStateSubsystem::ApplySkillBook(
	const mmo::SkillBookState& Snapshot, FString& OutError)
{
	FMMOClientSkillBook View;
	if (!BuildSkillBook(Snapshot, View, OutError)) return false;
	if (SkillBook.CharacterId != 0 && SkillBook.CharacterId != View.CharacterId)
	{
		OutError = TEXT("skill_book_character_conflict");
		return false;
	}
	if (SkillBook.Revision != 0 && View.Revision < SkillBook.Revision)
	{
		OutError = TEXT("skill_book_revision_regressed");
		return false;
	}
	View.CooldownRevision = SkillBook.CooldownRevision;
	View.GlobalCooldownReadyAtMs = SkillBook.GlobalCooldownReadyAtMs;
	View.Cooldowns = SkillBook.Cooldowns;
	SkillBook = MoveTemp(View);
	OnSkillBookChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOCharacterGameplayStateSubsystem::ApplySkillBookSnapshot(
	const mmo::skill_wire::SkillBookWireResult& Snapshot,
	const uint64 ExpectedCatalogFingerprint,
	const int64 ExpectedCharacterId,
	const int64 ExpectedCasterEntityId,
	FString& OutError)
{
	if (!Snapshot.succeeded())
	{
		OutError = FString::Printf(TEXT("skill_book_server_rejected_%u"),
			static_cast<uint8>(Snapshot.code));
		return false;
	}
	if (ExpectedCatalogFingerprint == 0
		|| Snapshot.catalog_fingerprint != ExpectedCatalogFingerprint)
	{
		OutError = TEXT("skill_catalog_fingerprint_mismatch");
		return false;
	}

	mmo::SkillBookState BookSource;
	BookSource.character_id = Snapshot.character_id;
	BookSource.learned_skills = Snapshot.learned_skills;
	BookSource.revision = Snapshot.skill_book_revision;
	FMMOClientSkillBook View;
	if (!BuildSkillBook(BookSource, View, OutError)) return false;

	mmo::SkillCooldownCollectionState CooldownSource;
	CooldownSource.character_id = Snapshot.character_id;
	CooldownSource.revision = Snapshot.cooldown_revision;
	CooldownSource.cooldowns = Snapshot.cooldowns;
	CooldownSource.global_ready_at_ms = Snapshot.global_ready_at_ms;
	int64 CooldownCharacterId = 0;
	if (!BuildCooldowns(CooldownSource, View.Cooldowns, CooldownCharacterId,
		View.CooldownRevision, View.GlobalCooldownReadyAtMs, OutError))
	{
		return false;
	}
	if (CooldownCharacterId != View.CharacterId
		|| !ToGameplayInt64(Snapshot.caster_entity_id.value, View.CasterEntityId)
		|| !ToGameplayInt64(Snapshot.catalog_fingerprint, View.CatalogFingerprint))
	{
		OutError = TEXT("skill_book_snapshot_identity_invalid");
		return false;
	}
	if (ExpectedCharacterId <= 0 || ExpectedCasterEntityId <= 0
		|| View.CharacterId != ExpectedCharacterId
		|| View.CasterEntityId != ExpectedCasterEntityId)
	{
		OutError = TEXT("skill_book_active_session_identity_mismatch");
		return false;
	}
	for (const FMMOClientSkillCooldown& Cooldown : View.Cooldowns)
	{
		if (!View.LearnedSkills.ContainsByPredicate(
			[&Cooldown](const FMMOClientLearnedSkill& Skill)
			{
				return Skill.SkillId == Cooldown.SkillId;
			}))
		{
			OutError = TEXT("cooldown_references_unlearned_skill");
			return false;
		}
	}
	View.ServerTimestampMs = Snapshot.server_timestamp_ms;
	View.RemainingSkillEnergy = Snapshot.remaining_skill_energy;

	if (SkillBook.CharacterId != 0 && SkillBook.CharacterId != View.CharacterId)
	{
		OutError = TEXT("skill_book_character_conflict");
		return false;
	}
	if ((SkillBook.Revision != 0 && View.Revision < SkillBook.Revision)
		|| (SkillBook.CooldownRevision != 0
			&& View.CooldownRevision < SkillBook.CooldownRevision))
	{
		OutError = TEXT("skill_book_snapshot_revision_regressed");
		return false;
	}

	SkillBook = MoveTemp(View);
	OnSkillBookChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOCharacterGameplayStateSubsystem::ApplySkillCooldowns(
	const mmo::SkillCooldownCollectionState& Snapshot, FString& OutError)
{
	TArray<FMMOClientSkillCooldown> Cooldowns;
	int64 CharacterId = 0;
	int64 Revision = 0;
	int64 GlobalReadyAtMs = 0;
	if (!BuildCooldowns(Snapshot, Cooldowns, CharacterId, Revision,
		GlobalReadyAtMs, OutError)) return false;
	if (SkillBook.CharacterId != 0 && SkillBook.CharacterId != CharacterId)
	{
		OutError = TEXT("skill_cooldown_character_conflict");
		return false;
	}
	if (SkillBook.CooldownRevision != 0 && Revision < SkillBook.CooldownRevision)
	{
		OutError = TEXT("skill_cooldown_revision_regressed");
		return false;
	}
	if (!SkillBook.LearnedSkills.IsEmpty())
	{
		for (const FMMOClientSkillCooldown& Cooldown : Cooldowns)
		{
			if (!SkillBook.LearnedSkills.ContainsByPredicate(
				[&Cooldown](const FMMOClientLearnedSkill& Skill)
				{
					return Skill.SkillId == Cooldown.SkillId;
				}))
			{
				OutError = TEXT("cooldown_references_unlearned_skill");
				return false;
			}
		}
	}
	SkillBook.CharacterId = CharacterId;
	SkillBook.CooldownRevision = Revision;
	SkillBook.GlobalCooldownReadyAtMs = GlobalReadyAtMs;
	SkillBook.Cooldowns = MoveTemp(Cooldowns);
	OnSkillBookChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOCharacterGameplayStateSubsystem::ApplyQuestJournal(
	const mmo::QuestJournalState& Snapshot, FString& OutError)
{
	FMMOClientQuestJournal View;
	if (!BuildQuestJournal(Snapshot, View, OutError)) return false;
	if (QuestJournal.CharacterId != 0 && QuestJournal.CharacterId != View.CharacterId)
	{
		OutError = TEXT("quest_journal_character_conflict");
		return false;
	}
	if (QuestJournal.Revision != 0 && View.Revision < QuestJournal.Revision)
	{
		OutError = TEXT("quest_journal_revision_regressed");
		return false;
	}
	QuestJournal = MoveTemp(View);
	OnQuestJournalChanged.Broadcast();
	OutError.Reset();
	return true;
}

void UMMOCharacterGameplayStateSubsystem::ClearAuthoritativeGameplayState()
{
	const bool bHadSkills = SkillBook.CharacterId > 0;
	const bool bHadQuests = QuestJournal.CharacterId > 0;
	SkillBook = FMMOClientSkillBook{};
	QuestJournal = FMMOClientQuestJournal{};
	if (bHadSkills) OnSkillBookChanged.Broadcast();
	if (bHadQuests) OnQuestJournalChanged.Broadcast();
}
