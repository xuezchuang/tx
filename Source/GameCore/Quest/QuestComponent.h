#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MMO/Client/MMOClientTypes.h"
#include "RPGTypes.h"
#include "QuestComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnQuestChangedSignature);

UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class GAMECORE_API UQuestComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UQuestComponent();

	UPROPERTY(BlueprintAssignable, Category = "RPG|Quest")
	FOnQuestChangedSignature OnQuestChanged;

	UFUNCTION(BlueprintCallable, Category = "RPG|Quest")
	bool AcceptQuest(const FString& QuestId);

	UFUNCTION(BlueprintCallable, Category = "RPG|Quest")
	void NotifyMonsterKilled(const FString& MonsterId);

	UFUNCTION(BlueprintCallable, Category = "RPG|Quest")
	bool CompleteQuest(const FString& QuestId);

	UFUNCTION(BlueprintPure, Category = "RPG|Quest")
	EQuestState GetQuestState(const FString& QuestId) const;

	void ApplyAuthoritativeQuestJournal(const FMMOClientQuestJournal& NewJournal);

	void ClearAuthoritativeQuestJournal();

	UFUNCTION(BlueprintPure, Category = "MMO|Quest")
	bool IsAuthoritativeQuestJournalActive() const { return bAuthoritativeQuestJournalActive; }

	UFUNCTION(BlueprintPure, Category = "MMO|Quest")
	FMMOClientQuestJournal GetAuthoritativeQuestJournal() const { return AuthoritativeQuestJournal; }

	UFUNCTION(BlueprintPure, Category = "MMO|Quest")
	bool FindAuthoritativeQuest(int64 QuestId, FMMOClientQuestState& OutQuest) const;

	TArray<FQuestProgressSave> GetQuestProgressArray() const;
	void SetQuestProgressArray(const TArray<FQuestProgressSave>& ProgressArray);

private:
	UPROPERTY(VisibleAnywhere, Category = "RPG|Quest")
	TMap<FString, FQuestProgressSave> ActiveQuests;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Quest")
	FMMOClientQuestJournal AuthoritativeQuestJournal;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Quest")
	bool bAuthoritativeQuestJournalActive = false;
};
