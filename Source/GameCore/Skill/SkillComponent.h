#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MMO/Client/MMOClientTypes.h"
#include "SkillComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOSkillStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOSkillCastStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOSkillCastRequestedSignature, const FMMOClientSkillCastIntent&, Intent);

UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class GAMECORE_API USkillComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USkillComponent();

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

	void ApplyAuthoritativeSkillBook(const FMMOClientSkillBook& NewSkillBook);

	void ClearAuthoritativeSkillBook();

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool IsAuthoritativeSkillBookActive() const { return bAuthoritativeSkillBookActive; }

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	FMMOClientSkillBook GetAuthoritativeSkillBook() const { return AuthoritativeSkillBook; }

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool FindLearnedSkill(int64 SkillId, FMMOClientLearnedSkill& OutSkill) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	float GetAuthoritativeCooldownRemaining(int64 SkillId, int64 ServerNowMs = 0) const;

	UFUNCTION(BlueprintCallable, Category = "MMO|Skill")
	bool BindSkillToActionBar(int32 SlotIndex, int64 SkillId);

	UFUNCTION(BlueprintPure, Category = "MMO|Skill")
	bool GetActionBarSlot(int32 SlotIndex, FMMOClientActionBarSlot& OutSlot) const;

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

private:
	UPROPERTY(VisibleAnywhere, Category = "RPG|Skill")
	TMap<FString, float> CooldownEndTimes;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	FMMOClientSkillBook AuthoritativeSkillBook;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	FMMOClientSkillCastState AuthoritativeSkillCastState;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	TArray<FMMOClientActionBarSlot> ActionBarSlots;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Skill")
	bool bAuthoritativeSkillBookActive = false;
};
