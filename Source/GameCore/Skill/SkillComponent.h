#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "SkillComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOSkillStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOSkillCastStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOSkillCastRequestedSignature, const FMMOClientSkillCastIntent&, Intent);

USTRUCT(BlueprintType)
struct GAMECORE_API FMMOClientAuthoritativeSkillReadiness
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int64 SkillId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	bool bCooldownStateKnown = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	bool bSkillEnergyKnown = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	bool bHasEnoughSkillEnergy = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	bool bHasAvailableCharge = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	bool bCanRequestCast = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 RequiredSkillEnergy = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 RemainingSkillEnergy = -1;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 AvailableCharges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	int32 MaximumCharges = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	float SkillCooldownRemainingSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	float GlobalCooldownRemainingSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	float NextChargeRemainingSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	float BlockingRemainingSeconds = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Skill")
	FString FailureReason;
};

UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class GAMECORE_API USkillComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USkillComponent();
	static constexpr int32 ActionBarSlotCount = 30;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Skill")
	FOnMMOSkillStateChangedSignature OnAuthoritativeSkillStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Skill")
	FOnMMOSkillCastStateChangedSignature OnAuthoritativeSkillCastStateChanged;

	// Presentation/input raises intent only. A network adapter must serialize it;
	// this component never predicts damage, costs, cooldowns, or success.
	UPROPERTY(BlueprintAssignable, Category = "MMO|Skill")
	FOnMMOSkillCastRequestedSignature OnAuthoritativeSkillCastRequested;

	UFUNCTION(BlueprintCallable, Category = "RPG|Skill")
	bool TryCastSkill(const FString& SkillId);

	UFUNCTION(BlueprintPure, Category = "RPG|Skill")
	float GetCooldownRemaining(const FString& SkillId) const;

	UFUNCTION(BlueprintPure, Category = "RPG|Skill")
	float GetGlobalCooldownRemaining() const;

	void ApplyAuthoritativeSkillBook(const FMMOClientSkillBook& NewSkillBook);

	void ClearAuthoritativeSkillBook();

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool IsAuthoritativeSkillBookActive() const { return bAuthoritativeSkillBookActive; }

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	FMMOClientSkillBook GetAuthoritativeSkillBook() const { return AuthoritativeSkillBook; }

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool FindLearnedSkill(int64 SkillId, FMMOClientLearnedSkill& OutSkill) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool FindAuthoritativeSkillCooldown(
		int64 SkillId, FMMOClientSkillCooldown& OutCooldown) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	FMMOClientAuthoritativeSkillReadiness EvaluateAuthoritativeSkillReadiness(
		int64 SkillId, int32 RequiredSkillEnergy, int64 ServerNowMs = 0) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	float GetAuthoritativeCooldownRemaining(int64 SkillId, int64 ServerNowMs = 0) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	float GetAuthoritativeGlobalCooldownRemaining(int64 ServerNowMs = 0) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool HasAuthoritativeSkillEnergy() const { return AuthoritativeRemainingSkillEnergy >= 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	int32 GetAuthoritativeRemainingSkillEnergy() const { return AuthoritativeRemainingSkillEnergy; }

	void ApplyAuthoritativeCooldownResult(
		int64 SkillId, int64 SkillReadyAtMs, int64 GlobalReadyAtMs,
		int64 ServerTimestampMs = 0, int32 RemainingSkillEnergy = -1);
	bool ApplyAuthoritativeRuntimeCooldown(
		const FMMOClientRuntimeSkillCooldownState& RuntimeCooldown);
	void ClearAuthoritativeRuntimeCooldowns();
	void ClearAuthoritativeRuntimeEnergy();
	void ApplyAuthoritativeSkillEnergy(
		int32 RemainingSkillEnergy, int64 ServerTimestampMs = 0,
		int64 EventSequence = 0);

	UFUNCTION(BlueprintCallable, Category = "MMO|Skill")
	bool BindSkillToActionBar(int32 SlotIndex, int64 SkillId);

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool GetActionBarSlot(int32 SlotIndex, FMMOClientActionBarSlot& OutSlot) const;

	TArray<FMMOClientActionBarSlot> GetActionBarBindings() const
	{
		return ActionBarSlots;
	}
	void ReplaceActionBarBindings(
		const TArray<FMMOClientActionBarSlot>& NewBindings);
	void ClearActionBarBindings();

	UFUNCTION(BlueprintCallable, Category = "MMO|Skill")
	bool RequestAuthoritativeSkillCast(
		int64 SkillId, const FMMOClientTargetSpec& Target, FString& OutError);

	void ApplyAuthoritativeSkillCastState(const FMMOClientSkillCastState& NewCastState);
	void ClearAuthoritativeSkillCastState();

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	FMMOClientSkillCastState GetAuthoritativeSkillCastState() const { return AuthoritativeSkillCastState; }

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool IsAuthoritativeSkillCastActive() const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	float GetAuthoritativeSkillCastProgress(int64 ServerNowMs = 0) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	int64 GetAuthoritativeServerNowMs() const { return ResolveAuthoritativeServerNowMs(0); }

private:
	UPROPERTY(VisibleAnywhere, Category = "RPG|Skill")
	TMap<FString, float> CooldownEndTimes;

	UPROPERTY(VisibleAnywhere, Category = "RPG|Skill")
	float GlobalCooldownEndTime = 0.0f;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	FMMOClientSkillBook AuthoritativeSkillBook;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	FMMOClientSkillCastState AuthoritativeSkillCastState;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	TArray<FMMOClientActionBarSlot> ActionBarSlots;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	bool bAuthoritativeSkillBookActive = false;

	TMap<int64, int64> AuthoritativeSkillReadyAtMs;
	int64 AuthoritativeGlobalReadyAtMs = 0;
	TMap<int64, int64> RuntimeCooldownEventSequenceBySkill;
	TMap<int64, FMMOClientRuntimeSkillCooldownState> RuntimeCooldownOverlayBySkill;
	int64 RuntimeGlobalCooldownEventSequence = 0;
	bool bRuntimeCooldownAuthorityActive = false;
	int64 AuthoritativeServerTimestampAtSyncMs = 0;
	double AuthoritativeServerTimestampSyncSeconds = 0.0;
	int32 AuthoritativeRemainingSkillEnergy = -1;
	int64 AuthoritativeSkillEnergyEventSequence = 0;

	bool SetAuthoritativeSkillEnergy(
		int32 RemainingSkillEnergy, int64 ServerTimestampMs,
		int64 EventSequence);
	bool IsActionBarSkillEligible(int64 SkillId) const;
	int64 ResolveAuthoritativeServerNowMs(int64 ExplicitServerNowMs) const;
};
