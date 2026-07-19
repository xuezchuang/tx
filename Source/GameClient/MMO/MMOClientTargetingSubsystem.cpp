#include "MMO/MMOClientTargetingSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "Misc/DateTime.h"

namespace
{
	int64 TargetingUtcNowMs()
	{
		const FDateTime Now = FDateTime::UtcNow();
		return Now.ToUnixTimestamp() * 1000 + Now.GetMillisecond();
	}
}

void UMMOClientTargetingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UGameInstance* GameInstance = GetGameInstance();
	if (!GameInstance) return;
	if (UMMOCombatStateSubsystem* CombatState =
		GameInstance->GetSubsystem<UMMOCombatStateSubsystem>())
	{
		CombatStateSubsystem = CombatState;
		CombatState->OnMonsterStateChanged.AddUniqueDynamic(
			this, &UMMOClientTargetingSubsystem::HandleMonsterStateChanged);
	}
	if (UMMOWorldInteractionStateSubsystem* WorldState =
		GameInstance->GetSubsystem<UMMOWorldInteractionStateSubsystem>())
	{
		WorldStateSubsystem = WorldState;
		WorldState->OnNpcStateChanged.AddUniqueDynamic(
			this, &UMMOClientTargetingSubsystem::HandleNpcStateChanged);
	}
}

void UMMOClientTargetingSubsystem::Deinitialize()
{
	if (UMMOCombatStateSubsystem* CombatState = CombatStateSubsystem.Get())
	{
		CombatState->OnMonsterStateChanged.RemoveDynamic(
			this, &UMMOClientTargetingSubsystem::HandleMonsterStateChanged);
	}
	if (UMMOWorldInteractionStateSubsystem* WorldState = WorldStateSubsystem.Get())
	{
		WorldState->OnNpcStateChanged.RemoveDynamic(
			this, &UMMOClientTargetingSubsystem::HandleNpcStateChanged);
	}
	ClearCurrentTarget();
	CombatStateSubsystem.Reset();
	WorldStateSubsystem.Reset();
	Super::Deinitialize();
}

bool UMMOClientTargetingSubsystem::SelectEntity(
	const FMMOClientEntityRef Entity, const FVector ViewerLocation, FString& OutError)
{
	if (Entity.EntityId <= 0 || Entity.Kind == EMMOClientEntityKind::Unknown
		|| ViewerLocation.ContainsNaN())
	{
		OutError = TEXT("target_identity_or_viewer_invalid");
		return false;
	}
	FVector Location;
	EMMOClientTargetDisposition Disposition = EMMOClientTargetDisposition::Unknown;
	if (!ResolveEntity(Entity, Location, Disposition))
	{
		OutError = TEXT("target_entity_not_found");
		return false;
	}
	CommitTarget(Entity, Location, Disposition, ViewerLocation);
	OutError.Reset();
	return true;
}

bool UMMOClientTargetingSubsystem::SelectBestMonster(
	const FVector ViewOrigin, const FVector ViewDirection,
	const float MaximumDistance, const float MinimumAimDot, FString& OutError)
{
	if (ViewOrigin.ContainsNaN() || ViewDirection.ContainsNaN()
		|| ViewDirection.IsNearlyZero() || !FMath::IsFinite(MaximumDistance)
		|| MaximumDistance <= 0.0f || !FMath::IsFinite(MinimumAimDot)
		|| MinimumAimDot < -1.0f || MinimumAimDot > 1.0f)
	{
		OutError = TEXT("target_search_parameters_invalid");
		return false;
	}
	const UMMOCombatStateSubsystem* CombatState = CombatStateSubsystem.Get();
	if (!CombatState)
	{
		OutError = TEXT("combat_state_unavailable");
		return false;
	}
	const FVector Direction = ViewDirection.GetSafeNormal();
	const double MaximumDistanceSquared = FMath::Square(static_cast<double>(MaximumDistance));
	double BestScore = -TNumericLimits<double>::Max();
	const FMMOClientMonsterInstance* Best = nullptr;
	const TArray<FMMOClientMonsterInstance> Monsters = CombatState->GetMonsters();
	for (const FMMOClientMonsterInstance& Monster : Monsters)
	{
		if (Monster.LifeState != EMMOClientMonsterLifeState::Alive
			&& Monster.LifeState != EMMOClientMonsterLifeState::Spawning) continue;
		const FVector Offset = Monster.Location - ViewOrigin;
		const double DistanceSquared = Offset.SizeSquared();
		if (DistanceSquared > MaximumDistanceSquared || DistanceSquared <= UE_DOUBLE_SMALL_NUMBER) continue;
		const double Dot = FVector::DotProduct(Direction, Offset.GetSafeNormal());
		if (Dot < MinimumAimDot) continue;
		const double Score = Dot * 1000000.0 - FMath::Sqrt(DistanceSquared);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = &Monster;
		}
	}
	if (!Best)
	{
		OutError = TEXT("no_target_in_view");
		return false;
	}
	FMMOClientEntityRef Entity;
	Entity.EntityId = Best->EntityId;
	Entity.Kind = EMMOClientEntityKind::Monster;
	CommitTarget(Entity, Best->Location, EMMOClientTargetDisposition::Hostile, ViewOrigin);
	OutError.Reset();
	return true;
}

bool UMMOClientTargetingSubsystem::RefreshCurrentTarget(const FVector ViewerLocation)
{
	if (!CurrentTarget.bValid || ViewerLocation.ContainsNaN()) return false;
	FVector Location;
	EMMOClientTargetDisposition Disposition = EMMOClientTargetDisposition::Unknown;
	if (!ResolveEntity(CurrentTarget.Entity, Location, Disposition))
	{
		ClearCurrentTarget();
		return false;
	}
	CurrentTarget.LastKnownLocation = Location;
	CurrentTarget.Disposition = Disposition;
	CurrentTarget.Distance = FVector::Distance(ViewerLocation, Location);
	OnCurrentTargetChanged.Broadcast(CurrentTarget);
	return true;
}

void UMMOClientTargetingSubsystem::ClearCurrentTarget()
{
	if (!CurrentTarget.bValid) return;
	CurrentTarget = FMMOClientTargetSelection{};
	OnCurrentTargetChanged.Broadcast(CurrentTarget);
}

bool UMMOClientTargetingSubsystem::BuildCurrentEntityTargetSpec(
	FMMOClientTargetSpec& OutTarget) const
{
	OutTarget = FMMOClientTargetSpec{};
	if (!CurrentTarget.bValid || CurrentTarget.Entity.EntityId <= 0) return false;
	OutTarget.Kind = EMMOClientTargetKind::Entity;
	OutTarget.Entity = CurrentTarget.Entity;
	OutTarget.Location = CurrentTarget.LastKnownLocation;
	return true;
}

void UMMOClientTargetingSubsystem::HandleMonsterStateChanged(const int64 EntityId)
{
	if (!CurrentTarget.bValid || (EntityId != 0 && CurrentTarget.Entity.EntityId != EntityId)) return;
	if (EntityId == 0)
	{
		ClearCurrentTarget();
		return;
	}
	FVector Location;
	EMMOClientTargetDisposition Disposition;
	if (!ResolveEntity(CurrentTarget.Entity, Location, Disposition)
		|| Disposition == EMMOClientTargetDisposition::Dead)
	{
		ClearCurrentTarget();
		return;
	}
	CurrentTarget.LastKnownLocation = Location;
	CurrentTarget.Disposition = Disposition;
	OnCurrentTargetChanged.Broadcast(CurrentTarget);
}

void UMMOClientTargetingSubsystem::HandleNpcStateChanged(const int64 EntityId)
{
	if (!CurrentTarget.bValid || CurrentTarget.Entity.Kind != EMMOClientEntityKind::Npc
		|| (EntityId != 0 && CurrentTarget.Entity.EntityId != EntityId)) return;
	if (EntityId == 0)
	{
		ClearCurrentTarget();
		return;
	}
	FVector Location;
	EMMOClientTargetDisposition Disposition;
	if (!ResolveEntity(CurrentTarget.Entity, Location, Disposition))
	{
		ClearCurrentTarget();
		return;
	}
	CurrentTarget.LastKnownLocation = Location;
	CurrentTarget.Disposition = Disposition;
	OnCurrentTargetChanged.Broadcast(CurrentTarget);
}

bool UMMOClientTargetingSubsystem::ResolveEntity(
	const FMMOClientEntityRef Entity, FVector& OutLocation,
	EMMOClientTargetDisposition& OutDisposition) const
{
	OutLocation = FVector::ZeroVector;
	OutDisposition = EMMOClientTargetDisposition::Unknown;
	if (Entity.Kind == EMMOClientEntityKind::Monster)
	{
		FMMOClientMonsterInstance Monster;
		const UMMOCombatStateSubsystem* CombatState = CombatStateSubsystem.Get();
		if (!CombatState || !CombatState->FindMonster(Entity.EntityId, Monster)) return false;
		OutLocation = Monster.Location;
		OutDisposition = (Monster.LifeState == EMMOClientMonsterLifeState::Dead
			|| Monster.LifeState == EMMOClientMonsterLifeState::Despawning)
			? EMMOClientTargetDisposition::Dead : EMMOClientTargetDisposition::Hostile;
		return Monster.LifeState != EMMOClientMonsterLifeState::Inactive;
	}
	if (Entity.Kind == EMMOClientEntityKind::Npc)
	{
		FMMOClientNpcInstance Npc;
		const UMMOWorldInteractionStateSubsystem* WorldState = WorldStateSubsystem.Get();
		if (!WorldState || !WorldState->FindNpc(Entity.EntityId, Npc)) return false;
		OutLocation = Npc.Location;
		OutDisposition = EMMOClientTargetDisposition::Neutral;
		return true;
	}
	return false;
}

void UMMOClientTargetingSubsystem::CommitTarget(
	const FMMOClientEntityRef& Entity, const FVector& Location,
	const EMMOClientTargetDisposition Disposition, const FVector& ViewerLocation)
{
	CurrentTarget.bValid = true;
	CurrentTarget.Entity = Entity;
	CurrentTarget.Disposition = Disposition;
	CurrentTarget.LastKnownLocation = Location;
	CurrentTarget.Distance = FVector::Distance(ViewerLocation, Location);
	CurrentTarget.SelectedAtMs = TargetingUtcNowMs();
	OnCurrentTargetChanged.Broadcast(CurrentTarget);
}
