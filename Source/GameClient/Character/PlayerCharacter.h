#pragma once

#include "CoreMinimal.h"
#include "Character/BaseCharacter.h"
#include "InputActionValue.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Client/MMOMovementTypes.h"
#include "PlayerCharacter.generated.h"

namespace mmo::skill_wire { struct SkillCastWireResult; }
enum class EMMONetworkState : uint8;

class UCameraComponent;
class UEquipmentComponent;
class UInputAction;
class UInputMappingContext;
class UInventoryComponent;
class UMMOClientStateSubsystem;
class UMMOCombatStateSubsystem;
class UMMOCharacterGameplayStateSubsystem;
class UMMOClientTargetingSubsystem;
class UMMOClientMovementStateSubsystem;
class UMMONetworkSubsystem;
class UQuestComponent;
class USpringArmComponent;
struct FMMOClientRuntimeRecoveryApplied;
struct FMMOClientRuntimeResourceState;
struct FYijianSkillDefinition;

UCLASS()
class GAMECLIENT_API APlayerCharacter : public ABaseCharacter
{
	GENERATED_BODY()

public:
	APlayerCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

	UFUNCTION(BlueprintPure, Category = "RPG|Player")
	UInventoryComponent* GetInventoryComponent() const { return InventoryComponent; }

	UFUNCTION(BlueprintPure, Category = "RPG|Player")
	UEquipmentComponent* GetEquipmentComponent() const { return EquipmentComponent; }

	UFUNCTION(BlueprintPure, Category = "RPG|Player")
	UQuestComponent* GetQuestComponent() const { return QuestComponent; }

	const TArray<FString>& GetKnownSkillIds() const { return KnownSkillIds; }

	UFUNCTION(BlueprintCallable, Category = "RPG|Skill")
	bool CastSkillSlot(int32 SlotIndex);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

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

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|Input")
	TObjectPtr<UInputAction> TargetAction;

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
#if WITH_DEV_AUTOMATION_TESTS
	friend class FMMOPlayerRuntimeResourceProjectionTest;
#endif
	bool bSprinting = false;
	float LastQinggongTime = -1000.0f;
	float TargetRefreshAccumulator = 0.0f;
	float MovementSampleAccumulator = 0.0f;
	int64 NextMovementInputSequence = 1;
	bool bHasPendingMovementCorrection = false;
	FVector PendingMovementCorrectionLocation = FVector::ZeroVector;
	FRotator PendingMovementCorrectionRotation = FRotator::ZeroRotator;
	TWeakObjectPtr<UMMOClientStateSubsystem> MMOStateSubsystem;
	TWeakObjectPtr<UMMOCombatStateSubsystem> MMOCombatStateSubsystem;
	TWeakObjectPtr<UMMOCharacterGameplayStateSubsystem> MMOGameplayStateSubsystem;
	TWeakObjectPtr<UMMOClientTargetingSubsystem> MMOTargetingSubsystem;
	TWeakObjectPtr<UMMOClientMovementStateSubsystem> MMOMovementStateSubsystem;
	TWeakObjectPtr<UMMONetworkSubsystem> MMONetworkSubsystem;
	FDelegateHandle SkillCastResultHandle;
	FDelegateHandle NetworkStateChangedHandle;
	FDelegateHandle RuntimeRecoveryAppliedHandle;

	void BindMMOClientState();
	UFUNCTION()
	void HandleMMOClientStateChanged();
	UFUNCTION()
	void HandleMMOSkillCastsChanged(int64 CasterEntityId);
	UFUNCTION()
	void HandleMMORuntimeResourceChanged(
		int64 EntityId, EMMOClientResourceType ResourceType);
	UFUNCTION()
	void HandleMMORuntimeSkillCooldownChanged(int64 SkillId);
	UFUNCTION()
	void HandleMMOCombatStateCleared();
	UFUNCTION()
	void HandleMMOSkillBookChanged();
	UFUNCTION()
	void HandleMMOQuestJournalChanged();
	UFUNCTION()
	void HandleMMOLocalMovementCorrection(const FMMOClientMovementCorrection& Correction);
	UFUNCTION()
	void HandleMMOSkillCastRequested(const FMMOClientSkillCastIntent& Intent);
	void HandleMMOSkillCastResult(const mmo::skill_wire::SkillCastWireResult& Result);
	void HandleMMORuntimeRecoveryApplied(
		const FMMOClientRuntimeRecoveryApplied& Applied);
	void HandleMMONetworkStateChanged(EMMONetworkState OldState, EMMONetworkState NewState);
	static bool ApplyMMORuntimeResourceProjection(
		int64 LocalEntityId,
		const FMMOClientRuntimeResourceState& Projection,
		UAttributeComponent* Attributes,
		USkillComponent* Skills);
	static void ClearMMORuntimeProjectionState(
		UAttributeComponent* Attributes, USkillComponent* Skills);
	bool BuildMMOSkillTarget(const FYijianSkillDefinition& Skill, FMMOClientTargetSpec& OutTarget) const;
	void InitializeDefaultSkillActionBar();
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
	void CastSkillFour();
	void CastSkillFive();
	void CastSkillSix();
	void CastSkillSeven();
	void CastSkillEight();
	void CastSkillNine();
	void CastSkillZero();
	void Interact();
	void SelectTarget();
	void SampleAuthoritativeMovement(float DeltaSeconds);
	void UpdateSprintSpeed();
};
