#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MMOMonsterPresentationSubsystem.generated.h"

class AMonsterCharacter;
class UMMOCombatStateSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMMOMonsterActorChangedSignature, int64, EntityId, AMonsterCharacter*, Actor);

// World-scoped presentation bridge. Canonical monster data remains in the
// GameInstance combat-state subsystem; this class only owns UE Actor views.
UCLASS()
class GAMECLIENT_API UMMOMonsterPresentationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Monster")
	FOnMMOMonsterActorChangedSignature OnMonsterActorChanged;

	UFUNCTION(BlueprintCallable, Category = "MMO|Monster")
	bool RegisterMonsterActor(int64 EntityId, AMonsterCharacter* Actor);

	UFUNCTION(BlueprintCallable, Category = "MMO|Monster")
	void UnregisterMonsterActor(int64 EntityId, AMonsterCharacter* Actor);

	UFUNCTION(BlueprintPure, Category = "MMO|Monster")
	AMonsterCharacter* FindMonsterActor(int64 EntityId) const;

	UFUNCTION(BlueprintCallable, Category = "MMO|Monster")
	void SetAutomaticSpawningEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "MMO|Monster")
	bool IsAutomaticSpawningEnabled() const { return bAutomaticSpawningEnabled; }

private:
	UFUNCTION()
	void HandleMonsterStateChanged(int64 EntityId);

	AMonsterCharacter* SpawnDefaultMonster(int64 EntityId);
	void ClearPresentationActors();

	TWeakObjectPtr<UMMOCombatStateSubsystem> CombatStateSubsystem;
	TMap<int64, TWeakObjectPtr<AMonsterCharacter>> MonsterActorsByEntityId;
	TSet<TWeakObjectPtr<AMonsterCharacter>> AutomaticallySpawnedActors;
	bool bAutomaticSpawningEnabled = true;
};
