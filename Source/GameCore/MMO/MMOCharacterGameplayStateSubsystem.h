#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Domain/PersistenceTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOCharacterGameplayStateSubsystem.generated.h"

namespace mmo::skill_wire { struct SkillBookWireResult; }

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOAuthoritativeSkillBookChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOAuthoritativeQuestJournalChangedSignature);

// Holds character aggregates that arrive independently from the bootstrap
// snapshot. It validates revisions and commits each aggregate atomically.
UCLASS()
class GAMECORE_API UMMOCharacterGameplayStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Skill")
	FOnMMOAuthoritativeSkillBookChangedSignature OnSkillBookChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Quest")
	FOnMMOAuthoritativeQuestJournalChangedSignature OnQuestJournalChanged;

	bool ApplySkillBook(const mmo::SkillBookState& Snapshot, FString& OutError);
	bool ApplySkillBookSnapshot(
		const mmo::skill_wire::SkillBookWireResult& Snapshot,
		uint64 ExpectedCatalogFingerprint,
		int64 ExpectedCharacterId,
		int64 ExpectedCasterEntityId,
		FString& OutError);
	bool ApplySkillCooldowns(
		const mmo::SkillCooldownCollectionState& Snapshot, FString& OutError);
	bool ApplyQuestJournal(const mmo::QuestJournalState& Snapshot, FString& OutError);

	void ClearAuthoritativeGameplayState();

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool HasSkillBook() const { return SkillBook.CharacterId > 0 && SkillBook.Revision > 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	FMMOClientSkillBook GetSkillBook() const { return SkillBook; }

	UFUNCTION(BlueprintPure, Category = "MMO|Quest")
	bool HasQuestJournal() const { return QuestJournal.CharacterId > 0 && QuestJournal.Revision > 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Quest")
	FMMOClientQuestJournal GetQuestJournal() const { return QuestJournal; }

private:
	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	FMMOClientSkillBook SkillBook;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Quest")
	FMMOClientQuestJournal QuestJournal;
};
