#include "Combat/CombatComponent.h"

#include "Attributes/AttributeComponent.h"
#include "Combat/GameplayTargetInterface.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

UCombatComponent::UCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UCombatComponent::BasicAttack()
{
	if (bAuthoritativeCombatMode)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[MMO] BasicAttack requires a server command in authoritative mode."));
		return false;
	}
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const float Now = World->GetTimeSeconds();
	if (Now - LastBasicAttackTime < BasicAttackCooldown)
	{
		return false;
	}

	LastBasicAttackTime = Now;
	return DealAreaDamage(TEXT("basic_attack"), 0.0f, BasicAttackRange, BasicAttackRadius);
}

bool UCombatComponent::ExecuteSkill(const FSkillConfigRow& SkillConfig)
{
	if (bAuthoritativeCombatMode)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[MMO] ExecuteSkill requires a server command in authoritative mode."));
		return false;
	}
	if (SkillConfig.TargetType == ESkillTargetType::Self)
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Skill %s is self-targeted; no combat effect is defined yet."), *SkillConfig.SkillId);
		return true;
	}

	return DealAreaDamage(SkillConfig.SkillId, SkillConfig.SkillPower, SkillConfig.Range, SkillConfig.Radius);
}

bool UCombatComponent::ApplyDamageToActor(AActor* TargetActor, float SkillPower, const FString& SourceId)
{
	if (bAuthoritativeCombatMode) return false;
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !TargetActor || TargetActor == OwnerActor || !IsHostileTarget(TargetActor))
	{
		return false;
	}

	UAttributeComponent* SourceAttributes = OwnerActor->FindComponentByClass<UAttributeComponent>();
	UAttributeComponent* TargetAttributes = TargetActor->FindComponentByClass<UAttributeComponent>();
	if (!SourceAttributes || !TargetAttributes || SourceAttributes->IsDead() || TargetAttributes->IsDead())
	{
		return false;
	}
	if (TargetAttributes->IsAuthoritativeProgressionActive()
		|| TargetAttributes->IsAuthoritativeCombatStateActive())
	{
		return false;
	}

	const float FinalDamage = FMath::Max(1.0f, SourceAttributes->GetAttackPower() + SkillPower - TargetAttributes->GetDefensePower());
	const float AppliedDamage = TargetAttributes->ApplyDamage(FinalDamage, OwnerActor);

	UE_LOG(LogTemp, Log, TEXT("[RPG] Damage source=%s attacker=%s target=%s attack=%.1f skill=%.1f defense=%.1f final=%.1f applied=%.1f"),
		*SourceId,
		*GetNameSafe(OwnerActor),
		*GetNameSafe(TargetActor),
		SourceAttributes->GetAttackPower(),
		SkillPower,
		TargetAttributes->GetDefensePower(),
		FinalDamage,
		AppliedDamage);

	if (TargetAttributes->IsDead())
	{
		FString TargetConfigId;
		if (TargetActor->GetClass()->ImplementsInterface(UGameplayTargetInterface::StaticClass()))
		{
			TargetConfigId = IGameplayTargetInterface::Execute_GetTargetConfigId(TargetActor);
			IGameplayTargetInterface::Execute_HandleKilledBy(TargetActor, OwnerActor);
		}

		OnTargetKilled.Broadcast(TargetActor, TargetConfigId);
	}

	return AppliedDamage > 0.0f;
}

void UCombatComponent::ConfigureBasicAttack(float InRange, float InRadius, float InCooldown)
{
	BasicAttackRange = FMath::Max(1.0f, InRange);
	BasicAttackRadius = FMath::Max(1.0f, InRadius);
	BasicAttackCooldown = FMath::Max(0.1f, InCooldown);
}

bool UCombatComponent::DealAreaDamage(const FString& SourceId, float SkillPower, float Range, float Radius)
{
	TArray<AActor*> Targets;
	CollectTargets(Range, Radius, Targets);

	bool bHitAnyTarget = false;
	for (AActor* Target : Targets)
	{
		bHitAnyTarget |= ApplyDamageToActor(Target, SkillPower, SourceId);
	}

	if (!bHitAnyTarget)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[RPG] %s hit no targets for %s"), *GetNameSafe(GetOwner()), *SourceId);
	}

	return bHitAnyTarget;
}

void UCombatComponent::CollectTargets(float Range, float Radius, TArray<AActor*>& OutTargets) const
{
	OutTargets.Reset();

	const AActor* OwnerActor = GetOwner();
	const UWorld* World = GetWorld();
	if (!OwnerActor || !World)
	{
		return;
	}

	const FVector Origin = OwnerActor->GetActorLocation();
	const float ClampedRange = FMath::Max(0.0f, Range);
	const FVector Center = Origin + OwnerActor->GetActorForwardVector() * (ClampedRange * 0.5f);
	const FCollisionShape Shape = FCollisionShape::MakeSphere(FMath::Max(FMath::Max(1.0f, Radius), ClampedRange * 0.5f));
	const FCollisionObjectQueryParams ObjectQueryParams(ECC_Pawn);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RPGCombatOverlap), false, OwnerActor);

	TArray<FOverlapResult> Overlaps;
	if (!World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, ObjectQueryParams, Shape, QueryParams))
	{
		return;
	}

	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* Candidate = Result.GetActor();
		if (Candidate && Candidate != OwnerActor && IsHostileTarget(Candidate))
		{
			OutTargets.AddUnique(Candidate);
		}
	}
}

bool UCombatComponent::IsHostileTarget(AActor* Candidate) const
{
	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !Candidate)
	{
		return false;
	}

	if (!OwnerActor->GetClass()->ImplementsInterface(UGameplayTargetInterface::StaticClass()) ||
		!Candidate->GetClass()->ImplementsInterface(UGameplayTargetInterface::StaticClass()))
	{
		return false;
	}

	const ECombatFaction SourceFaction = IGameplayTargetInterface::Execute_GetCombatFaction(OwnerActor);
	const ECombatFaction TargetFaction = IGameplayTargetInterface::Execute_GetCombatFaction(Candidate);
	return SourceFaction != ECombatFaction::Neutral &&
		TargetFaction != ECombatFaction::Neutral &&
		SourceFaction != TargetFaction;
}
