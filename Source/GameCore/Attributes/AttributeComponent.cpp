#include "Attributes/AttributeComponent.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UAttributeComponent::UAttributeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UAttributeComponent::BeginPlay()
{
	Super::BeginPlay();
	ClampResources();
	ApplyMovementSpeed();
}

void UAttributeComponent::InitializeAttributes(int32 InLevel, float InMaxHealth, float InMaxMana, float InAttack, float InDefense, float InMoveSpeed, float InMaxStamina)
{
	Level = FMath::Max(1, InLevel);
	MaxHealth = FMath::Max(1.0f, InMaxHealth);
	MaxMana = FMath::Max(0.0f, InMaxMana);
	Attack = FMath::Max(0.0f, InAttack);
	Defense = FMath::Max(0.0f, InDefense);
	MoveSpeed = FMath::Max(1.0f, InMoveSpeed);
	MaxStamina = FMath::Max(0.0f, InMaxStamina);
	CurrentHealth = GetMaxHealthValue();
	CurrentMana = GetMaxManaValue();
	CurrentStamina = MaxStamina;
	bDead = false;
	ApplyMovementSpeed();
}

void UAttributeComponent::ApplySnapshot(const FAttributeSnapshot& Snapshot)
{
	Level = FMath::Max(1, Snapshot.Level);
	Experience = FMath::Max(0, Snapshot.Experience);
	ExperienceToNextLevel = FMath::Max(1, Snapshot.ExperienceToNextLevel);
	MaxHealth = FMath::Max(1.0f, Snapshot.MaxHealth);
	CurrentHealth = Snapshot.CurrentHealth;
	MaxMana = FMath::Max(0.0f, Snapshot.MaxMana);
	CurrentMana = Snapshot.CurrentMana;
	Attack = FMath::Max(0.0f, Snapshot.Attack);
	Defense = FMath::Max(0.0f, Snapshot.Defense);
	MoveSpeed = FMath::Max(1.0f, Snapshot.MoveSpeed);
	MaxStamina = FMath::Max(0.0f, Snapshot.MaxStamina);
	CurrentStamina = Snapshot.CurrentStamina;
	bDead = CurrentHealth <= 0.0f;
	ClampResources();
	ApplyMovementSpeed();
}

FAttributeSnapshot UAttributeComponent::MakeSnapshot() const
{
	FAttributeSnapshot Snapshot;
	Snapshot.Level = Level;
	Snapshot.Experience = Experience;
	Snapshot.ExperienceToNextLevel = ExperienceToNextLevel;
	Snapshot.MaxHealth = MaxHealth;
	Snapshot.CurrentHealth = CurrentHealth;
	Snapshot.MaxMana = MaxMana;
	Snapshot.CurrentMana = CurrentMana;
	Snapshot.Attack = Attack;
	Snapshot.Defense = Defense;
	Snapshot.MoveSpeed = MoveSpeed;
	Snapshot.MaxStamina = MaxStamina;
	Snapshot.CurrentStamina = CurrentStamina;
	return Snapshot;
}

float UAttributeComponent::ApplyDamage(float DamageAmount, AActor* DamageCauser)
{
	if (bDead || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	const float OldHealth = CurrentHealth;
	CurrentHealth = FMath::Max(0.0f, CurrentHealth - DamageAmount);
	OnHealthChanged.Broadcast(OldHealth, CurrentHealth, DamageCauser);

	UE_LOG(LogTemp, Log, TEXT("[RPG] %s took %.1f damage from %s. HP %.1f / %.1f"),
		*GetNameSafe(GetOwner()),
		DamageAmount,
		*GetNameSafe(DamageCauser),
		CurrentHealth,
		GetMaxHealthValue());

	if (CurrentHealth <= 0.0f)
	{
		bDead = true;
		OnDeath.Broadcast();
	}

	return OldHealth - CurrentHealth;
}

void UAttributeComponent::RestoreHealth(float Amount)
{
	if (Amount <= 0.0f || bDead)
	{
		return;
	}

	const float OldValue = CurrentHealth;
	CurrentHealth = FMath::Min(GetMaxHealthValue(), CurrentHealth + Amount);
	OnHealthChanged.Broadcast(OldValue, CurrentHealth, GetOwner());
}

void UAttributeComponent::RestoreMana(float Amount)
{
	if (Amount <= 0.0f)
	{
		return;
	}

	const float OldValue = CurrentMana;
	CurrentMana = FMath::Min(GetMaxManaValue(), CurrentMana + Amount);
	OnManaChanged.Broadcast(OldValue, CurrentMana);
}

void UAttributeComponent::RestoreStamina(float Amount)
{
	if (Amount <= 0.0f)
	{
		return;
	}

	const float OldValue = CurrentStamina;
	CurrentStamina = FMath::Min(GetMaxStaminaValue(), CurrentStamina + Amount);
	OnStaminaChanged.Broadcast(OldValue, CurrentStamina);
}

bool UAttributeComponent::SpendMana(float Amount)
{
	if (Amount <= 0.0f)
	{
		return true;
	}

	if (CurrentMana < Amount)
	{
		return false;
	}

	const float OldValue = CurrentMana;
	CurrentMana -= Amount;
	OnManaChanged.Broadcast(OldValue, CurrentMana);
	return true;
}

bool UAttributeComponent::SpendStamina(float Amount)
{
	if (Amount <= 0.0f)
	{
		return true;
	}

	if (CurrentStamina < Amount)
	{
		return false;
	}

	const float OldValue = CurrentStamina;
	CurrentStamina -= Amount;
	OnStaminaChanged.Broadcast(OldValue, CurrentStamina);
	return true;
}

void UAttributeComponent::AddExperience(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}

	Experience += Amount;
	UE_LOG(LogTemp, Log, TEXT("[RPG] %s gained %d exp. Current %d / %d"),
		*GetNameSafe(GetOwner()),
		Amount,
		Experience,
		ExperienceToNextLevel);

	while (Experience >= ExperienceToNextLevel)
	{
		Experience -= ExperienceToNextLevel;
		LevelUp();
	}
}

void UAttributeComponent::SetEquipmentBonuses(float HealthBonus, float ManaBonus, float AttackBonus, float DefenseBonus, float MoveSpeedBonus)
{
	EquipmentHealthBonus = HealthBonus;
	EquipmentManaBonus = ManaBonus;
	EquipmentAttackBonus = AttackBonus;
	EquipmentDefenseBonus = DefenseBonus;
	EquipmentMoveSpeedBonus = MoveSpeedBonus;
	ClampResources();
	ApplyMovementSpeed();
}

void UAttributeComponent::ReviveFull()
{
	bDead = false;
	const float OldHealth = CurrentHealth;
	CurrentHealth = GetMaxHealthValue();
	CurrentMana = GetMaxManaValue();
	CurrentStamina = GetMaxStaminaValue();
	OnHealthChanged.Broadcast(OldHealth, CurrentHealth, GetOwner());
}

void UAttributeComponent::LevelUp()
{
	const int32 OldLevel = Level;
	Level += 1;
	ExperienceToNextLevel = FMath::RoundToInt(ExperienceToNextLevel * 1.25f + 25.0f);
	MaxHealth += 12.0f;
	MaxMana += 6.0f;
	Attack += 2.0f;
	Defense += 1.0f;
	MaxStamina += 4.0f;
	CurrentHealth = GetMaxHealthValue();
	CurrentMana = GetMaxManaValue();
	CurrentStamina = GetMaxStaminaValue();
	OnLevelChanged.Broadcast(OldLevel, Level);

	UE_LOG(LogTemp, Log, TEXT("[RPG] %s leveled up: %d -> %d"), *GetNameSafe(GetOwner()), OldLevel, Level);
}

void UAttributeComponent::ClampResources()
{
	CurrentHealth = FMath::Clamp(CurrentHealth, 0.0f, GetMaxHealthValue());
	CurrentMana = FMath::Clamp(CurrentMana, 0.0f, GetMaxManaValue());
	CurrentStamina = FMath::Clamp(CurrentStamina, 0.0f, GetMaxStaminaValue());
}

void UAttributeComponent::ApplyMovementSpeed() const
{
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
		{
			Movement->MaxWalkSpeed = GetMoveSpeedValue();
		}
	}
}
