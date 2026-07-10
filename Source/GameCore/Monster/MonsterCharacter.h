#pragma once

#include "CoreMinimal.h"
#include "Character/BaseCharacter.h"
#include "MMO/Client/MMOClientTypes.h"
#include "RPGTypes.h"
#include "MonsterCharacter.generated.h"

UCLASS()
class GAMECORE_API AMonsterCharacter : public ABaseCharacter
{
	GENERATED_BODY()

public:
	AMonsterCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleKilledBy_Implementation(AActor* Killer) override;

	UFUNCTION(BlueprintCallable, Category = "RPG|Monster")
	void LoadMonsterConfig();

	UFUNCTION(BlueprintCallable, Category = "RPG|Monster")
	void SetMonsterId(const FString& InMonsterId);

	UFUNCTION(BlueprintPure, Category = "RPG|Monster")
	EMonsterAIState GetAIState() const { return AIState; }

	void ApplyAuthoritativeMonsterState(const FMMOClientMonsterInstance& State);
	void ClearAuthoritativeMonsterState();

	UFUNCTION(BlueprintPure, Category = "MMO|Monster")
	bool IsAuthoritativeMonster() const { return bAuthoritativeMonster; }

	UFUNCTION(BlueprintPure, Category = "MMO|Monster")
	int64 GetAuthoritativeEntityId() const { return AuthoritativeEntityId; }

protected:
	virtual void BeginPlay() override;
	virtual void HandleDeath() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Monster")
	FString MonsterId = TEXT("monster_wolf_001");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Monster")
	float PatrolRadius = 500.0f;

private:
	UPROPERTY(VisibleAnywhere, Category = "RPG|Monster")
	EMonsterAIState AIState = EMonsterAIState::Idle;

	UPROPERTY()
	TObjectPtr<AActor> TargetActor;

	FVector SpawnLocation = FVector::ZeroVector;
	FVector PatrolDestination = FVector::ZeroVector;
	float LastAttackTime = -1000.0f;
	FMonsterConfigRow MonsterConfigCache;
	FTimerHandle RespawnTimerHandle;
	bool bAuthoritativeMonster = false;
	int64 AuthoritativeEntityId = 0;
	int64 AuthoritativeRevision = 0;

	bool IsAuthoritativeOnlineSession() const;
	void UpdateAI(float DeltaSeconds);
	void FindTarget();
	void UpdatePatrol(float DeltaSeconds);
	void UpdateChase(float DeltaSeconds);
	void UpdateAttack(float DeltaSeconds);
	void MoveToward(const FVector& Destination, float ScaleValue);
	void PickPatrolDestination();
	void Respawn();
};
