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
	if (bAuthoritativeProgressionActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] InitializeAttributes cannot overwrite authoritative progression."));
		return;
	}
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
	if (bAuthoritativeProgressionActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Local attribute snapshots cannot overwrite authoritative progression."));
		return;
	}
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
	if (bAuthoritativeCombatStateActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Local damage cannot mutate authoritative combat resources."));
		return 0.0f;
	}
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
	if (bAuthoritativeCombatStateActive) return;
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
	if (bAuthoritativeCombatStateActive) return;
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
	if (bAuthoritativeCombatStateActive) return;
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
	if (bAuthoritativeCombatStateActive) return false;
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
	if (bAuthoritativeCombatStateActive) return false;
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
	if (bAuthoritativeProgressionActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] AddExperience is server-authoritative while an MMO character snapshot is active."));
		return;
	}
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

void UAttributeComponent::ApplyAuthoritativeProgression(const int32 InLevel, const int64 InExperience)
{
	const int32 OldLevel = Level;
	Level = FMath::Max(1, InLevel);
	Experience = static_cast<int32>(FMath::Clamp<int64>(InExperience, 0, MAX_int32));
	bAuthoritativeProgressionActive = true;
	if (OldLevel != Level) OnLevelChanged.Broadcast(OldLevel, Level);
}

void UAttributeComponent::ClearAuthoritativeProgression()
{
	bAuthoritativeProgressionActive = false;
}

void UAttributeComponent::SetEquipmentBonuses(float HealthBonus, float ManaBonus, float AttackBonus, float DefenseBonus, float MoveSpeedBonus)
{
	if (bAuthoritativeProgressionActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Local equipment bonuses cannot overwrite authoritative equipment state."));
		return;
	}
	SetEquipmentBonusesInternal(HealthBonus, ManaBonus, AttackBonus, DefenseBonus, MoveSpeedBonus);
}

void UAttributeComponent::SetAuthoritativeEquipmentBonuses(
	float HealthBonus, float ManaBonus, float AttackBonus, float DefenseBonus, float MoveSpeedBonus)
{
	SetEquipmentBonusesInternal(HealthBonus, ManaBonus, AttackBonus, DefenseBonus, MoveSpeedBonus);
}

void UAttributeComponent::ApplyAuthoritativeCombatSnapshot(
	const TArray<FMMOClientAttributeValue>& Attributes,
	const TArray<FMMOClientResourcePool>& Resources,
	const bool bInDead)
{
	const float OldHealth = CurrentHealth;
	const float OldMana = CurrentMana;
	for (const FMMOClientAttributeValue& Attribute : Attributes)
	{
		const float Value = static_cast<float>(Attribute.FinalValue);
		switch (Attribute.Attribute)
		{
		case EMMOClientAttributeType::MaxHealth: MaxHealth = FMath::Max(1.0f, Value); break;
		case EMMOClientAttributeType::MaxMana: MaxMana = FMath::Max(0.0f, Value); break;
		case EMMOClientAttributeType::PhysicalAttack:
		case EMMOClientAttributeType::SpellPower: Attack = FMath::Max(0.0f, Value); break;
		case EMMOClientAttributeType::Armor:
		case EMMOClientAttributeType::MagicResistance: Defense = FMath::Max(0.0f, Value); break;
		case EMMOClientAttributeType::MoveSpeed: MoveSpeed = FMath::Max(1.0f, Value); break;
		default: break;
		}
	}
	for (const FMMOClientResourcePool& Resource : Resources)
	{
		const float Current = static_cast<float>(Resource.Current);
		const float Maximum = static_cast<float>(Resource.Maximum);
		switch (Resource.Type)
		{
		case EMMOClientResourceType::Health:
			MaxHealth = FMath::Max(1.0f, Maximum);
			CurrentHealth = Current;
			break;
		case EMMOClientResourceType::Mana:
			MaxMana = FMath::Max(0.0f, Maximum);
			CurrentMana = Current;
			break;
		case EMMOClientResourceType::Stamina:
			MaxStamina = FMath::Max(0.0f, Maximum);
			CurrentStamina = Current;
			break;
		default: break;
		}
	}
	bDead = bInDead;
	bAuthoritativeCombatStateActive = true;
	ClampResources();
	ApplyMovementSpeed();
	if (!FMath::IsNearlyEqual(OldHealth, CurrentHealth))
		OnHealthChanged.Broadcast(OldHealth, CurrentHealth, GetOwner());
	if (!FMath::IsNearlyEqual(OldMana, CurrentMana))
		OnManaChanged.Broadcast(OldMana, CurrentMana);
}

void UAttributeComponent::ClearAuthoritativeCombatSnapshot()
{
	bAuthoritativeCombatStateActive = false;
}

void UAttributeComponent::ApplyAuthoritativeHealthCurrent(const float NewCurrentHealth)
{
	if (!FMath::IsFinite(NewCurrentHealth) || NewCurrentHealth < 0.0f) return;
	const float OldHealth = CurrentHealth;
	const bool bWasDead = bDead;
	// Runtime events carry an absolute current value but not a maximum. Preserve
	// a known larger maximum while still accepting a valid authoritative value.
	MaxHealth = FMath::Max(MaxHealth, NewCurrentHealth - EquipmentHealthBonus);
	CurrentHealth = NewCurrentHealth;
	bDead = CurrentHealth <= 0.0f;
	bAuthoritativeCombatStateActive = true;
	if (!FMath::IsNearlyEqual(OldHealth, CurrentHealth))
	{
		OnHealthChanged.Broadcast(OldHealth, CurrentHealth, GetOwner());
	}
	if (!bWasDead && bDead)
	{
		OnDeath.Broadcast();
	}
}

void UAttributeComponent::ApplyAuthoritativeManaCurrent(const float NewCurrentMana)
{
	if (!FMath::IsFinite(NewCurrentMana) || NewCurrentMana < 0.0f) return;
	const float OldMana = CurrentMana;
	// The cast response currently carries only the remaining value. Preserve a
	// known larger maximum, but do not clamp a valid authoritative current value.
	MaxMana = FMath::Max(MaxMana, NewCurrentMana - EquipmentManaBonus);
	CurrentMana = NewCurrentMana;
	bAuthoritativeCombatStateActive = true;
	if (!FMath::IsNearlyEqual(OldMana, CurrentMana))
	{
		OnManaChanged.Broadcast(OldMana, CurrentMana);
	}
}

void UAttributeComponent::SetEquipmentBonusesInternal(
	float HealthBonus, float ManaBonus, float AttackBonus, float DefenseBonus, float MoveSpeedBonus)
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
	if (bAuthoritativeCombatStateActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Local revive cannot overwrite authoritative combat state."));
		return;
	}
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
