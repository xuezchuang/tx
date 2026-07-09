#pragma once

#include "CoreMinimal.h"
#include "Character/BaseCharacter.h"
#include "NPCCharacter.generated.h"

UCLASS()
class GAMECORE_API ANPCCharacter : public ABaseCharacter
{
	GENERATED_BODY()

public:
	ANPCCharacter();

	UFUNCTION(BlueprintCallable, Category = "RPG|NPC")
	void Interact(AActor* Interactor);

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|NPC")
	FString NpcId = TEXT("npc_village_elder_001");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|NPC")
	FString OfferedQuestId = TEXT("quest_kill_wolf_001");
};
