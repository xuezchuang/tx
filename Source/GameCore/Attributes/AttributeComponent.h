#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MMO/Client/MMOClientTypes.h"
#include "RPGTypes.h"
#include "AttributeComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnHealthChangedSignature, float, OldValue, float, NewValue, AActor*, Causer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFloatAttributeChangedSignature, float, OldValue, float, NewValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLevelChangedSignature, int32, OldLevel, int32, NewLevel);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDeathSignature);

UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class GAMECORE_API UAttributeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAttributeComponent();

	UPROPERTY(BlueprintAssignable, Category = "RPG|Attributes")
	FOnHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "RPG|Attributes")
	FOnFloatAttributeChangedSignature OnManaChanged;

	UPROPERTY(BlueprintAssignable, Category = "RPG|Attributes")
	FOnFloatAttributeChangedSignature OnStaminaChanged;

	UPROPERTY(BlueprintAssignable, Category = "RPG|Attributes")
	FOnLevelChangedSignature OnLevelChanged;

	UPROPERTY(BlueprintAssignable, Category = "RPG|Attributes")
	FOnDeathSignature OnDeath;

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	void InitializeAttributes(int32 InLevel, float InMaxHealth, float InMaxMana, float InAttack, float InDefense, float InMoveSpeed, float InMaxStamina);

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	void ApplySnapshot(const FAttributeSnapshot& Snapshot);

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	FAttributeSnapshot MakeSnapshot() const;

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	float ApplyDamage(float DamageAmount, AActor* DamageCauser);

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	void RestoreHealth(float Amount);

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	void RestoreMana(float Amount);

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	void RestoreStamina(float Amount);

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	bool SpendMana(float Amount);

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	bool SpendStamina(float Amount);

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	void AddExperience(int32 Amount);

	void ApplyAuthoritativeProgression(int32 InLevel, int64 InExperience);

	void ClearAuthoritativeProgression();

	UFUNCTION(BlueprintPure, Category = "MMO|Attributes")
	bool IsAuthoritativeProgressionActive() const { return bAuthoritativeProgressionActive; }

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	void SetEquipmentBonuses(float HealthBonus, float ManaBonus, float AttackBonus, float DefenseBonus, float MoveSpeedBonus);
	void SetAuthoritativeEquipmentBonuses(float HealthBonus, float ManaBonus, float AttackBonus, float DefenseBonus, float MoveSpeedBonus);
	void ApplyAuthoritativeCombatSnapshot(const TArray<FMMOClientAttributeValue>& Attributes,
		const TArray<FMMOClientResourcePool>& Resources, bool bInDead);
	void ApplyAuthoritativeHealthCurrent(float NewCurrentHealth);
	void ApplyAuthoritativeManaCurrent(float NewCurrentMana);
	void ClearAuthoritativeCombatSnapshot();

	UFUNCTION(BlueprintPure, Category = "MMO|Attributes")
	bool IsAuthoritativeCombatStateActive() const { return bAuthoritativeCombatStateActive; }

	UFUNCTION(BlueprintCallable, Category = "RPG|Attributes")
	void ReviveFull();

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	int32 GetLevel() const { return Level; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	int32 GetExperience() const { return Experience; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	int32 GetExperienceToNextLevel() const { return ExperienceToNextLevel; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetMaxHealthValue() const { return MaxHealth + EquipmentHealthBonus; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetCurrentMana() const { return CurrentMana; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetMaxManaValue() const { return MaxMana + EquipmentManaBonus; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetCurrentStamina() const { return CurrentStamina; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetMaxStaminaValue() const { return MaxStamina; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetAttackPower() const { return Attack + EquipmentAttackBonus; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetDefensePower() const { return Defense + EquipmentDefenseBonus; }

	UFUNCTION(BlueprintPure, Category = "RPG|Attributes")
	float GetMoveSpeedValue() const { return MoveSpeed + EquipmentMoveSpeedBonus; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	int32 Level = 1;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	int32 Experience = 0;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	int32 ExperienceToNextLevel = 100;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float MaxHealth = 100.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float CurrentHealth = 100.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float MaxMana = 50.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float CurrentMana = 50.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float Attack = 10.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float Defense = 2.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float MoveSpeed = 500.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float MaxStamina = 100.0f;

	UPROPERTY(EditAnywhere, Category = "RPG|Attributes")
	float CurrentStamina = 100.0f;

	UPROPERTY(VisibleAnywhere, Category = "RPG|Attributes")
	bool bDead = false;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Attributes")
	bool bAuthoritativeProgressionActive = false;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Attributes")
	bool bAuthoritativeCombatStateActive = false;

	float EquipmentHealthBonus = 0.0f;
	float EquipmentManaBonus = 0.0f;
	float EquipmentAttackBonus = 0.0f;
	float EquipmentDefenseBonus = 0.0f;
	float EquipmentMoveSpeedBonus = 0.0f;

	void LevelUp();
	void SetEquipmentBonusesInternal(float HealthBonus, float ManaBonus, float AttackBonus, float DefenseBonus, float MoveSpeedBonus);
	void ClampResources();
	void ApplyMovementSpeed() const;
};
