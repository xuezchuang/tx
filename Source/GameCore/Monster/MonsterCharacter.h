#pragma once

#include "CoreMinimal.h"
#include "Character/BaseCharacter.h"
#include "MMO/Client/MMOClientTypes.h"
#include "RPGTypes.h"
#include "MonsterCharacter.generated.h"

class UAnimationAsset;
class USkeletalMesh;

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
	FString MonsterId = TEXT("monster_skeleton_001");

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
	FTimerHandle DeathHideTimerHandle;
	bool bAuthoritativeMonster = false;
	int64 AuthoritativeEntityId = 0;
	int64 AuthoritativeRevision = 0;
	float AnimationLockEndTime = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> SkeletonMeshAsset;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SkeletonIdleAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SkeletonMoveAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SkeletonAttackAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SkeletonDeathAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SkeletonSpawnAnimation;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> SlimeMeshAsset;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SlimeIdleAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SlimeMoveAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SlimeAttackAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SlimeDeathAnimation;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> IdleAnimationAsset;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> MoveAnimationAsset;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> AttackAnimationAsset;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> DeathAnimationAsset;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> SpawnAnimationAsset;

	UPROPERTY(Transient)
	TObjectPtr<UAnimationAsset> CurrentAnimationAsset;

	bool IsAuthoritativeOnlineSession() const;
	void ApplyMonsterPresentation();
	void UpdatePresentationAnimation();
	void PlayMonsterAnimation(UAnimationAsset* Animation, bool bLooping, bool bLockUntilFinished = false);
	void HideDeadMonster();
	void UpdateAI(float DeltaSeconds);
	void FindTarget();
	void UpdatePatrol(float DeltaSeconds);
	void UpdateChase(float DeltaSeconds);
	void UpdateAttack(float DeltaSeconds);
	void MoveToward(const FVector& Destination, float ScaleValue);
	void PickPatrolDestination();
	void Respawn();
};
