#include "Monster/MonsterCharacter.h"

#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Inventory/InventoryComponent.h"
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
}

void AMonsterCharacter::BeginPlay()
{
	Super::BeginPlay();
	SpawnLocation = GetActorLocation();
	LoadMonsterConfig();
	PickPatrolDestination();
}

void AMonsterCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateAI(DeltaSeconds);
}

void AMonsterCharacter::LoadMonsterConfig()
{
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
	if (!InMonsterId.IsEmpty())
	{
		MonsterId = InMonsterId;
		CharacterConfigId = MonsterId;
		LoadMonsterConfig();
	}
}

void AMonsterCharacter::HandleKilledBy_Implementation(AActor* Killer)
{
	Super::HandleKilledBy_Implementation(Killer);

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
	AIState = EMonsterAIState::Dead;
	TargetActor = nullptr;
	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);

	const float Delay = FMath::Max(1.0f, MonsterConfigCache.RespawnDelay);
	GetWorldTimerManager().SetTimer(RespawnTimerHandle, this, &AMonsterCharacter::Respawn, Delay, false);
	UE_LOG(LogTemp, Log, TEXT("[RPG] Monster %s will respawn in %.1fs"), *MonsterId, Delay);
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
	AIState = EMonsterAIState::Respawn;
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
	UE_LOG(LogTemp, Log, TEXT("[RPG] Monster %s respawned"), *MonsterId);
}
