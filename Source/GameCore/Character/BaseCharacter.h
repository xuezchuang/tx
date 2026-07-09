#pragma once

#include "CoreMinimal.h"
#include "Combat/GameplayTargetInterface.h"
#include "GameFramework/Character.h"
#include "RPGTypes.h"
#include "BaseCharacter.generated.h"

class UAttributeComponent;
class UCombatComponent;
class USkillComponent;
class UStaticMeshComponent;

UCLASS(Abstract)
class GAMECORE_API ABaseCharacter : public ACharacter, public IGameplayTargetInterface
{
	GENERATED_BODY()

public:
	ABaseCharacter();

	UFUNCTION(BlueprintPure, Category = "RPG|Character")
	UAttributeComponent* GetAttributeComponent() const { return AttributeComponent; }

	UFUNCTION(BlueprintPure, Category = "RPG|Character")
	UCombatComponent* GetCombatComponent() const { return CombatComponent; }

	UFUNCTION(BlueprintPure, Category = "RPG|Character")
	USkillComponent* GetSkillComponent() const { return SkillComponent; }

	UFUNCTION(BlueprintPure, Category = "RPG|Character")
	UStaticMeshComponent* GetPlaceholderMeshComponent() const { return PlaceholderMeshComponent; }

	virtual FString GetTargetConfigId_Implementation() const override;
	virtual ECombatFaction GetCombatFaction_Implementation() const override;
	virtual void HandleKilledBy_Implementation(AActor* Killer) override;

protected:
	virtual void BeginPlay() override;
	virtual void HandleDeath();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Components")
	TObjectPtr<UAttributeComponent> AttributeComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Components")
	TObjectPtr<UCombatComponent> CombatComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Components")
	TObjectPtr<USkillComponent> SkillComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Components")
	TObjectPtr<UStaticMeshComponent> PlaceholderMeshComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Character")
	ECombatFaction CombatFaction = ECombatFaction::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Character")
	FString CharacterConfigId;

private:
	UFUNCTION()
	void OnCharacterDeath();
};
