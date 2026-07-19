#include "Monster/MonsterCharacter.h"

#include "Animation/AnimationAsset.h"
#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Inventory/InventoryComponent.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Quest/QuestComponent.h"
#include "UObject/ConstructorHelpers.h"

AMonsterCharacter::AMonsterCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	CombatFaction = ECombatFaction::Monster;
	CharacterConfigId = MonsterId;
	GetCharacterMovement()->bRunPhysicsWithNoController = true;

	GetMesh()->SetHiddenInGame(true);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -92.0f));
	GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	if (PlaceholderMeshComponent)
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> MonsterMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		if (MonsterMesh.Succeeded())
		{
			PlaceholderMeshComponent->SetStaticMesh(MonsterMesh.Object);
		}
		PlaceholderMeshComponent->SetHiddenInGame(false);
		PlaceholderMeshComponent->SetRelativeScale3D(FVector(0.9f, 0.9f, 0.9f));
	}

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SkeletonMeshFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Skeleton/SK_Skeleton.SK_Skeleton"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SkeletonIdleFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Idle.SK_SkeletonSkeletonArmature_Skeleton_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SkeletonMoveFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Running.SK_SkeletonSkeletonArmature_Skeleton_Running"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SkeletonAttackFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Attack.SK_SkeletonSkeletonArmature_Skeleton_Attack"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SkeletonDeathFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Death.SK_SkeletonSkeletonArmature_Skeleton_Death"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SkeletonSpawnFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Spawn.SK_SkeletonSkeletonArmature_Skeleton_Spawn"));
	SkeletonMeshAsset = SkeletonMeshFinder.Object;
	SkeletonIdleAnimation = SkeletonIdleFinder.Object;
	SkeletonMoveAnimation = SkeletonMoveFinder.Object;
	SkeletonAttackAnimation = SkeletonAttackFinder.Object;
	SkeletonDeathAnimation = SkeletonDeathFinder.Object;
	SkeletonSpawnAnimation = SkeletonSpawnFinder.Object;

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SlimeMeshFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Slime/SK_Slime.SK_Slime"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SlimeIdleFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Slime/SK_SlimeArmature_Slime_Idle.SK_SlimeArmature_Slime_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SlimeMoveFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Slime/SK_SlimeArmature_Slime_Walk.SK_SlimeArmature_Slime_Walk"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SlimeAttackFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Slime/SK_SlimeArmature_Slime_Attack.SK_SlimeArmature_Slime_Attack"));
	static ConstructorHelpers::FObjectFinder<UAnimationAsset> SlimeDeathFinder(
		TEXT("/Game/GameClient/Monsters/Quaternius/Slime/SK_SlimeArmature_Slime_Death.SK_SlimeArmature_Slime_Death"));
	SlimeMeshAsset = SlimeMeshFinder.Object;
	SlimeIdleAnimation = SlimeIdleFinder.Object;
	SlimeMoveAnimation = SlimeMoveFinder.Object;
	SlimeAttackAnimation = SlimeAttackFinder.Object;
	SlimeDeathAnimation = SlimeDeathFinder.Object;

	ApplyMonsterPresentation();
}

void AMonsterCharacter::BeginPlay()
{
	Super::BeginPlay();
	SpawnLocation = GetActorLocation();
	LoadMonsterConfig();
	ApplyMonsterPresentation();
	PlayMonsterAnimation(IdleAnimationAsset, true);
	PickPatrolDestination();
}

void AMonsterCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bAuthoritativeMonster && IsAuthoritativeOnlineSession())
	{
		Destroy();
		return;
	}
	if (!bAuthoritativeMonster && !IsAuthoritativeOnlineSession())
	{
		UpdateAI(DeltaSeconds);
	}
	UpdatePresentationAnimation();
}

void AMonsterCharacter::LoadMonsterConfig()
{
	if (bAuthoritativeMonster || IsAuthoritativeOnlineSession())
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Local monster config cannot overwrite authoritative monster state."));
		return;
	}
	UWorld* World = GetWorld();
	UConfigManager* ConfigManager = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const FMonsterConfigRow* MonsterConfig = ConfigManager ? ConfigManager->GetMonsterConfig(MonsterId) : nullptr;
	if (MonsterConfig)
	{
		MonsterConfigCache = *MonsterConfig;
	}
	else
	{
		MonsterConfigCache.MonsterId = MonsterId;
		MonsterConfigCache.DisplayName = TEXT("Placeholder Monster");
		UE_LOG(LogTemp, Warning, TEXT("[RPG] Monster config not found: %s. Using fallback values."), *MonsterId);
	}

	CharacterConfigId = MonsterConfigCache.MonsterId;
	if (AttributeComponent)
	{
		AttributeComponent->InitializeAttributes(
			MonsterConfigCache.Level,
			MonsterConfigCache.MaxHealth,
			MonsterConfigCache.MaxMana,
			MonsterConfigCache.Attack,
			MonsterConfigCache.Defense,
			MonsterConfigCache.MoveSpeed,
			0.0f);
	}

	if (CombatComponent)
	{
		CombatComponent->ConfigureBasicAttack(MonsterConfigCache.AttackRange, 80.0f, MonsterConfigCache.AttackCooldown);
	}
}

void AMonsterCharacter::SetMonsterId(const FString& InMonsterId)
{
	if (bAuthoritativeMonster || IsAuthoritativeOnlineSession())
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Local monster identity cannot overwrite authoritative monster state."));
		return;
	}
	if (!InMonsterId.IsEmpty())
	{
		MonsterId = InMonsterId;
		CharacterConfigId = MonsterId;
		ApplyMonsterPresentation();
		LoadMonsterConfig();
	}
}

void AMonsterCharacter::HandleKilledBy_Implementation(AActor* Killer)
{
	Super::HandleKilledBy_Implementation(Killer);
	if (bAuthoritativeMonster || IsAuthoritativeOnlineSession()) return;

	if (!Killer)
	{
		return;
	}

	if (UAttributeComponent* KillerAttributes = Killer->FindComponentByClass<UAttributeComponent>())
	{
		KillerAttributes->AddExperience(MonsterConfigCache.ExpReward);
	}

	if (UInventoryComponent* KillerInventory = Killer->FindComponentByClass<UInventoryComponent>())
	{
		if (!MonsterConfigCache.DropItemId.IsEmpty())
		{
			KillerInventory->AddItem(MonsterConfigCache.DropItemId, 1);
		}
	}

	if (UQuestComponent* KillerQuest = Killer->FindComponentByClass<UQuestComponent>())
	{
		KillerQuest->NotifyMonsterKilled(MonsterConfigCache.MonsterId);
	}
}

void AMonsterCharacter::HandleDeath()
{
	Super::HandleDeath();
	if (bAuthoritativeMonster || IsAuthoritativeOnlineSession())
	{
		AIState = EMonsterAIState::Dead;
		return;
	}
	AIState = EMonsterAIState::Dead;
	TargetActor = nullptr;
	SetActorEnableCollision(false);
	PlayMonsterAnimation(DeathAnimationAsset, false, true);
	const float DeathPresentationSeconds = DeathAnimationAsset
		? FMath::Clamp(DeathAnimationAsset->GetPlayLength(), 0.35f, 2.5f) : 0.0f;
	if (DeathPresentationSeconds > 0.0f)
	{
		GetWorldTimerManager().SetTimer(
			DeathHideTimerHandle, this, &AMonsterCharacter::HideDeadMonster,
			DeathPresentationSeconds, false);
	}
	else
	{
		HideDeadMonster();
	}

	const float Delay = FMath::Max(1.0f, MonsterConfigCache.RespawnDelay);
	GetWorldTimerManager().SetTimer(RespawnTimerHandle, this, &AMonsterCharacter::Respawn, Delay, false);
	UE_LOG(LogTemp, Log, TEXT("[RPG] Monster %s will respawn in %.1fs"), *MonsterId, Delay);
}

void AMonsterCharacter::ApplyAuthoritativeMonsterState(const FMMOClientMonsterInstance& State)
{
	if (State.EntityId <= 0 || State.DefinitionId <= 0
		|| (bAuthoritativeMonster && State.EntityId != AuthoritativeEntityId)
		|| (AuthoritativeRevision != 0 && State.Revision != 0 && State.Revision < AuthoritativeRevision))
	{
		return;
	}
	bAuthoritativeMonster = true;
	AuthoritativeEntityId = State.EntityId;
	AuthoritativeRevision = State.Revision;
	const FVector PreviousLocation = GetActorLocation();
	const bool bWasDead = AIState == EMonsterAIState::Dead;
	const FString NewMonsterId = FString::Printf(TEXT("%lld"), State.DefinitionId);
	const bool bPresentationChanged = MonsterId != NewMonsterId;
	MonsterId = NewMonsterId;
	CharacterConfigId = MonsterId;
	if (bPresentationChanged)
	{
		ApplyMonsterPresentation();
	}
	SetActorLocationAndRotation(State.Location, State.Rotation, false, nullptr, ETeleportType::TeleportPhysics);

	const bool bDeadState = State.LifeState == EMMOClientMonsterLifeState::Dead
		|| State.LifeState == EMMOClientMonsterLifeState::Despawning;
	if (AttributeComponent)
	{
		AttributeComponent->ApplyAuthoritativeProgression(State.Level, 0);
		AttributeComponent->ApplyAuthoritativeCombatSnapshot(State.Attributes, State.Resources, bDeadState);
	}
	const bool bMoved = FVector::DistSquared2D(PreviousLocation, State.Location)
		> FMath::Square(5.0f);
	AIState = bDeadState
		? EMonsterAIState::Dead
		: (bMoved ? EMonsterAIState::Chase : EMonsterAIState::Idle);
	SetActorEnableCollision(!bDeadState);
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		if (bDeadState) Movement->DisableMovement();
		else Movement->SetMovementMode(MOVE_Walking);
	}
	if (bDeadState)
	{
		if (!bWasDead)
		{
			SetActorHiddenInGame(false);
			CurrentAnimationAsset = nullptr;
			PlayMonsterAnimation(DeathAnimationAsset, false, true);
			const float DeathPresentationSeconds = DeathAnimationAsset
				? FMath::Clamp(DeathAnimationAsset->GetPlayLength(), 0.35f, 2.5f)
				: 0.0f;
			if (DeathPresentationSeconds > 0.0f)
			{
				GetWorldTimerManager().SetTimer(DeathHideTimerHandle, this,
					&AMonsterCharacter::HideDeadMonster, DeathPresentationSeconds, false);
			}
			else
			{
				HideDeadMonster();
			}
		}
	}
	else
	{
		GetWorldTimerManager().ClearTimer(DeathHideTimerHandle);
		SetActorHiddenInGame(false);
		if (bWasDead)
		{
			CurrentAnimationAsset = nullptr;
			PlayMonsterAnimation(SpawnAnimationAsset ? SpawnAnimationAsset : IdleAnimationAsset,
				SpawnAnimationAsset == nullptr, SpawnAnimationAsset != nullptr);
		}
	}
}

void AMonsterCharacter::ApplyMonsterPresentation()
{
	const bool bUseSlime = MonsterId.Equals(TEXT("monster_slime_001"), ESearchCase::IgnoreCase)
		|| MonsterId == TEXT("402");
	USkeletalMesh* MeshAsset = bUseSlime ? SlimeMeshAsset.Get() : SkeletonMeshAsset.Get();
	IdleAnimationAsset = bUseSlime ? SlimeIdleAnimation : SkeletonIdleAnimation;
	MoveAnimationAsset = bUseSlime ? SlimeMoveAnimation : SkeletonMoveAnimation;
	AttackAnimationAsset = bUseSlime ? SlimeAttackAnimation : SkeletonAttackAnimation;
	DeathAnimationAsset = bUseSlime ? SlimeDeathAnimation : SkeletonDeathAnimation;
	SpawnAnimationAsset = bUseSlime ? nullptr : SkeletonSpawnAnimation;
	CurrentAnimationAsset = nullptr;
	AnimationLockEndTime = 0.0f;

	if (MeshAsset)
	{
		GetMesh()->SetSkeletalMesh(MeshAsset);
		GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -92.0f));
		GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		// Imported source bounds are about 5.1 m (Skeleton) and 1.95 m (Slime).
		// These scales place both cleanly inside the existing character capsules.
		GetMesh()->SetRelativeScale3D(bUseSlime ? FVector(0.50f) : FVector(0.35f));
		GetMesh()->SetHiddenInGame(false);
		if (PlaceholderMeshComponent) PlaceholderMeshComponent->SetHiddenInGame(true);
	}
	else
	{
		GetMesh()->SetHiddenInGame(true);
		if (PlaceholderMeshComponent) PlaceholderMeshComponent->SetHiddenInGame(false);
	}
}

void AMonsterCharacter::UpdatePresentationAnimation()
{
	if (AIState == EMonsterAIState::Dead || !GetWorld()) return;
	if (GetWorld()->GetTimeSeconds() < AnimationLockEndTime) return;
	const bool bMoving = AIState == EMonsterAIState::Patrol || AIState == EMonsterAIState::Chase;
	PlayMonsterAnimation(bMoving ? MoveAnimationAsset : IdleAnimationAsset, true);
}

void AMonsterCharacter::PlayMonsterAnimation(
	UAnimationAsset* Animation, const bool bLooping, const bool bLockUntilFinished)
{
	if (!Animation || !GetMesh() || CurrentAnimationAsset == Animation) return;
	GetMesh()->PlayAnimation(Animation, bLooping);
	CurrentAnimationAsset = Animation;
	if (bLockUntilFinished && GetWorld())
	{
		AnimationLockEndTime = GetWorld()->GetTimeSeconds()
			+ FMath::Max(0.05f, Animation->GetPlayLength());
	}
}

void AMonsterCharacter::HideDeadMonster()
{
	if (AIState == EMonsterAIState::Dead)
	{
		SetActorHiddenInGame(true);
	}
}

void AMonsterCharacter::ClearAuthoritativeMonsterState()
{
	bAuthoritativeMonster = false;
	AuthoritativeEntityId = 0;
	AuthoritativeRevision = 0;
	if (AttributeComponent)
	{
		AttributeComponent->ClearAuthoritativeCombatSnapshot();
		AttributeComponent->ClearAuthoritativeProgression();
	}
}

bool AMonsterCharacter::IsAuthoritativeOnlineSession() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UMMOClientStateSubsystem* State = GameInstance
		? GameInstance->GetSubsystem<UMMOClientStateSubsystem>()
		: nullptr;
	return State && State->HasAuthoritativeState();
}

void AMonsterCharacter::UpdateAI(float DeltaSeconds)
{
	if (!AttributeComponent || AttributeComponent->IsDead() || AIState == EMonsterAIState::Dead || AIState == EMonsterAIState::Respawn)
	{
		return;
	}

	switch (AIState)
	{
	case EMonsterAIState::Idle:
		FindTarget();
		if (TargetActor)
		{
			AIState = EMonsterAIState::Chase;
		}
		else
		{
			AIState = EMonsterAIState::Patrol;
		}
		break;
	case EMonsterAIState::Patrol:
		FindTarget();
		if (TargetActor)
		{
			AIState = EMonsterAIState::Chase;
		}
		else
		{
			UpdatePatrol(DeltaSeconds);
		}
		break;
	case EMonsterAIState::Chase:
		UpdateChase(DeltaSeconds);
		break;
	case EMonsterAIState::Attack:
		UpdateAttack(DeltaSeconds);
		break;
	default:
		break;
	}
}

void AMonsterCharacter::FindTarget()
{
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlayerPawn)
	{
		TargetActor = nullptr;
		return;
	}

	const float Distance = FVector::Dist(GetActorLocation(), PlayerPawn->GetActorLocation());
	TargetActor = Distance <= MonsterConfigCache.ChaseRange ? PlayerPawn : nullptr;
}

void AMonsterCharacter::UpdatePatrol(float DeltaSeconds)
{
	if (FVector::DistSquared(GetActorLocation(), PatrolDestination) < FMath::Square(80.0f))
	{
		PickPatrolDestination();
	}

	MoveToward(PatrolDestination, 0.35f);
}

void AMonsterCharacter::UpdateChase(float DeltaSeconds)
{
	if (!TargetActor)
	{
		AIState = EMonsterAIState::Idle;
		return;
	}

	const float Distance = FVector::Dist(GetActorLocation(), TargetActor->GetActorLocation());
	if (Distance > MonsterConfigCache.ChaseRange * 1.25f)
	{
		TargetActor = nullptr;
		AIState = EMonsterAIState::Idle;
		return;
	}

	if (Distance <= MonsterConfigCache.AttackRange)
	{
		AIState = EMonsterAIState::Attack;
		return;
	}

	MoveToward(TargetActor->GetActorLocation(), 1.0f);
}

void AMonsterCharacter::UpdateAttack(float DeltaSeconds)
{
	if (!TargetActor)
	{
		AIState = EMonsterAIState::Idle;
		return;
	}

	const float Distance = FVector::Dist(GetActorLocation(), TargetActor->GetActorLocation());
	if (Distance > MonsterConfigCache.AttackRange * 1.2f)
	{
		AIState = EMonsterAIState::Chase;
		return;
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (Now - LastAttackTime >= MonsterConfigCache.AttackCooldown)
	{
		LastAttackTime = Now;
		CurrentAnimationAsset = nullptr;
		PlayMonsterAnimation(AttackAnimationAsset, false, true);
		if (CombatComponent)
		{
			CombatComponent->ApplyDamageToActor(TargetActor, 0.0f, TEXT("monster_attack"));
		}
	}
}

void AMonsterCharacter::MoveToward(const FVector& Destination, float ScaleValue)
{
	const FVector Direction = (Destination - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		AddMovementInput(Direction, ScaleValue);
		SetActorRotation(Direction.Rotation());
	}
}

void AMonsterCharacter::PickPatrolDestination()
{
	const FVector RandomOffset = FVector(
		FMath::FRandRange(-PatrolRadius, PatrolRadius),
		FMath::FRandRange(-PatrolRadius, PatrolRadius),
		0.0f);
	PatrolDestination = SpawnLocation + RandomOffset;
}

void AMonsterCharacter::Respawn()
{
	if (bAuthoritativeMonster || IsAuthoritativeOnlineSession()) return;
	AIState = EMonsterAIState::Respawn;
	GetWorldTimerManager().ClearTimer(DeathHideTimerHandle);
	SetActorLocation(SpawnLocation);
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	LoadMonsterConfig();

	if (AttributeComponent)
	{
		AttributeComponent->ReviveFull();
	}
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}

	PickPatrolDestination();
	AIState = EMonsterAIState::Idle;
	CurrentAnimationAsset = nullptr;
	if (SpawnAnimationAsset)
	{
		PlayMonsterAnimation(SpawnAnimationAsset, false, true);
	}
	else
	{
		PlayMonsterAnimation(IdleAnimationAsset, true);
	}
	UE_LOG(LogTemp, Log, TEXT("[RPG] Monster %s respawned"), *MonsterId);
}
