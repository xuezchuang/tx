#pragma once

#include "CoreMinimal.h"
#include "Character/BaseCharacter.h"
#include "InputActionValue.h"
#include "PlayerCharacter.generated.h"

class UCameraComponent;
class UEquipmentComponent;
class UInputAction;
class UInputMappingContext;
class UInventoryComponent;
class UQuestComponent;
class USpringArmComponent;

UCLASS()
class GAMECLIENT_API APlayerCharacter : public ABaseCharacter
{
	GENERATED_BODY()

public:
	APlayerCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	UFUNCTION(BlueprintPure, Category = "RPG|Player")
	UInventoryComponent* GetInventoryComponent() const { return InventoryComponent; }

	UFUNCTION(BlueprintPure, Category = "RPG|Player")
	UEquipmentComponent* GetEquipmentComponent() const { return EquipmentComponent; }

	UFUNCTION(BlueprintPure, Category = "RPG|Player")
	UQuestComponent* GetQuestComponent() const { return QuestComponent; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Components")
	TObjectPtr<UInventoryComponent> InventoryComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Components")
	TObjectPtr<UEquipmentComponent> EquipmentComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "RPG|Components")
	TObjectPtr<UQuestComponent> QuestComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> QinggongAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> BasicAttackAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> SkillOneAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> SkillTwoAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> SkillThreeAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Skill")
	TArray<FString> KnownSkillIds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Movement")
	float SprintMultiplier = 1.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Movement")
	float SprintStaminaCostPerSecond = 12.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Movement")
	float StaminaRecoverPerSecond = 18.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Movement")
	float QinggongStaminaCost = 25.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|Movement")
	float QinggongCooldown = 2.5f;

private:
	bool bSprinting = false;
	float LastQinggongTime = -1000.0f;

	void BuildDefaultInputMapping();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void StartSprint();
	void StopSprint();
	void TryQinggong();
	void BasicAttack();
	void CastSkillOne();
	void CastSkillTwo();
	void CastSkillThree();
	void Interact();
	void UpdateSprintSpeed();
};
