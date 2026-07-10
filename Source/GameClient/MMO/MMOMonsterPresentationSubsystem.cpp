#include "MMO/MMOMonsterPresentationSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "Monster/MonsterCharacter.h"

void UMMOMonsterPresentationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UMMOCombatStateSubsystem* CombatState = GameInstance
		? GameInstance->GetSubsystem<UMMOCombatStateSubsystem>()
		: nullptr;
	if (!CombatState) return;
	CombatStateSubsystem = CombatState;
	CombatState->OnMonsterStateChanged.AddUniqueDynamic(
		this, &UMMOMonsterPresentationSubsystem::HandleMonsterStateChanged);
	for (const FMMOClientMonsterInstance& Monster : CombatState->GetMonsters())
	{
		HandleMonsterStateChanged(Monster.EntityId);
	}
}

void UMMOMonsterPresentationSubsystem::Deinitialize()
{
	if (UMMOCombatStateSubsystem* CombatState = CombatStateSubsystem.Get())
	{
		CombatState->OnMonsterStateChanged.RemoveDynamic(
			this, &UMMOMonsterPresentationSubsystem::HandleMonsterStateChanged);
	}
	ClearPresentationActors();
	CombatStateSubsystem.Reset();
	Super::Deinitialize();
}

bool UMMOMonsterPresentationSubsystem::RegisterMonsterActor(
	const int64 EntityId, AMonsterCharacter* Actor)
{
	if (EntityId <= 0 || !IsValid(Actor)) return false;
	if (Actor->IsAuthoritativeMonster()
		&& Actor->GetAuthoritativeEntityId() != EntityId) return false;

	if (TWeakObjectPtr<AMonsterCharacter>* Existing = MonsterActorsByEntityId.Find(EntityId))
	{
		if (AMonsterCharacter* ExistingActor = Existing->Get())
		{
			if (ExistingActor == Actor) return true;
			if (AutomaticallySpawnedActors.Remove(ExistingActor) > 0)
			{
				ExistingActor->Destroy();
			}
		}
	}
	MonsterActorsByEntityId.Add(EntityId, Actor);
	if (const UMMOCombatStateSubsystem* CombatState = CombatStateSubsystem.Get())
	{
		FMMOClientMonsterInstance State;
		if (CombatState->FindMonster(EntityId, State))
		{
			Actor->ApplyAuthoritativeMonsterState(State);
		}
	}
	OnMonsterActorChanged.Broadcast(EntityId, Actor);
	return true;
}

void UMMOMonsterPresentationSubsystem::UnregisterMonsterActor(
	const int64 EntityId, AMonsterCharacter* Actor)
{
	TWeakObjectPtr<AMonsterCharacter>* Existing = MonsterActorsByEntityId.Find(EntityId);
	if (!Existing || Existing->Get() != Actor) return;
	AutomaticallySpawnedActors.Remove(Actor);
	MonsterActorsByEntityId.Remove(EntityId);
	OnMonsterActorChanged.Broadcast(EntityId, nullptr);
}

AMonsterCharacter* UMMOMonsterPresentationSubsystem::FindMonsterActor(const int64 EntityId) const
{
	const TWeakObjectPtr<AMonsterCharacter>* Actor = MonsterActorsByEntityId.Find(EntityId);
	return Actor ? Actor->Get() : nullptr;
}

void UMMOMonsterPresentationSubsystem::SetAutomaticSpawningEnabled(const bool bEnabled)
{
	const bool bWasEnabled = bAutomaticSpawningEnabled;
	bAutomaticSpawningEnabled = bEnabled;
	if (!bWasEnabled && bEnabled)
	{
		if (const UMMOCombatStateSubsystem* CombatState = CombatStateSubsystem.Get())
		{
			for (const FMMOClientMonsterInstance& Monster : CombatState->GetMonsters())
			{
				HandleMonsterStateChanged(Monster.EntityId);
			}
		}
	}
}

void UMMOMonsterPresentationSubsystem::HandleMonsterStateChanged(const int64 EntityId)
{
	if (EntityId == 0)
	{
		ClearPresentationActors();
		return;
	}
	UMMOCombatStateSubsystem* CombatState = CombatStateSubsystem.Get();
	if (!CombatState) return;
	FMMOClientMonsterInstance State;
	if (!CombatState->FindMonster(EntityId, State)) return;

	AMonsterCharacter* Actor = FindMonsterActor(EntityId);
	const bool bShouldHaveActor = State.LifeState != EMMOClientMonsterLifeState::Inactive
		&& State.LifeState != EMMOClientMonsterLifeState::Despawning;
	if (!Actor && bAutomaticSpawningEnabled && bShouldHaveActor)
	{
		Actor = SpawnDefaultMonster(EntityId);
	}
	if (Actor)
	{
		Actor->ApplyAuthoritativeMonsterState(State);
		OnMonsterActorChanged.Broadcast(EntityId, Actor);
	}
}

AMonsterCharacter* UMMOMonsterPresentationSubsystem::SpawnDefaultMonster(const int64 EntityId)
{
	UMMOCombatStateSubsystem* CombatState = CombatStateSubsystem.Get();
	UWorld* World = GetWorld();
	if (!CombatState || !World) return nullptr;
	FMMOClientMonsterInstance State;
	if (!CombatState->FindMonster(EntityId, State)) return nullptr;

	FActorSpawnParameters Parameters;
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Parameters.Name = MakeUniqueObjectName(World, AMonsterCharacter::StaticClass(),
		FName(*FString::Printf(TEXT("MMOMonster_%lld"), EntityId)));
	AMonsterCharacter* Actor = World->SpawnActor<AMonsterCharacter>(
		AMonsterCharacter::StaticClass(), State.Location, State.Rotation, Parameters);
	if (!Actor) return nullptr;
	MonsterActorsByEntityId.Add(EntityId, Actor);
	AutomaticallySpawnedActors.Add(Actor);
	Actor->ApplyAuthoritativeMonsterState(State);
	return Actor;
}

void UMMOMonsterPresentationSubsystem::ClearPresentationActors()
{
	for (const TWeakObjectPtr<AMonsterCharacter>& Actor : AutomaticallySpawnedActors)
	{
		if (Actor.IsValid()) Actor->Destroy();
	}
	AutomaticallySpawnedActors.Reset();
	MonsterActorsByEntityId.Reset();
	OnMonsterActorChanged.Broadcast(0, nullptr);
}
