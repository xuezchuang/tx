#include "Skill/SkillComponent.h"

#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/DateTime.h"

namespace
{
	bool IsValidClientTarget(const FMMOClientTargetSpec& Target)
	{
		if (static_cast<uint8>(Target.Kind)
			> static_cast<uint8>(EMMOClientTargetKind::Direction)
			|| Target.Location.ContainsNaN() || Target.Direction.ContainsNaN())
		{
			return false;
		}
		if (Target.Kind == EMMOClientTargetKind::Entity)
		{
			return Target.Entity.EntityId > 0
				&& Target.Entity.Kind != EMMOClientEntityKind::Unknown;
		}
		if (Target.Kind == EMMOClientTargetKind::Direction)
		{
			return !Target.Direction.IsNearlyZero();
		}
		return true;
	}
}

USkillComponent::USkillComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool USkillComponent::TryCastSkill(const FString& SkillId)
{
	if (bAuthoritativeSkillBookActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] TryCastSkill must be sent as server intent while the authoritative skill book is active."));
		return false;
	}
	UWorld* World = GetWorld();
	if (!World || SkillId.IsEmpty())
	{
		return false;
	}

	UConfigManager* ConfigManager = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const FSkillConfigRow* SkillConfig = ConfigManager ? ConfigManager->GetSkillConfig(SkillId) : nullptr;
	if (!SkillConfig)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RPG] Skill config not found: %s"), *SkillId);
		return false;
	}

	const float Now = World->GetTimeSeconds();
	const float* EndTime = CooldownEndTimes.Find(SkillId);
	if (EndTime && *EndTime > Now)
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Skill %s cooldown remaining %.2f"), *SkillId, *EndTime - Now);
		return false;
	}

	AActor* OwnerActor = GetOwner();
	UAttributeComponent* Attributes = OwnerActor ? OwnerActor->FindComponentByClass<UAttributeComponent>() : nullptr;
	UCombatComponent* Combat = OwnerActor ? OwnerActor->FindComponentByClass<UCombatComponent>() : nullptr;
	if (!Attributes || !Combat || Attributes->IsDead())
	{
		return false;
	}

	if (Attributes->GetCurrentMana() < SkillConfig->ManaCost || Attributes->GetCurrentStamina() < SkillConfig->StaminaCost)
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Not enough resource for skill %s"), *SkillId);
		return false;
	}

	const bool bExecuted = Combat->ExecuteSkill(*SkillConfig);
	if (!bExecuted)
	{
		return false;
	}

	Attributes->SpendMana(SkillConfig->ManaCost);
	Attributes->SpendStamina(SkillConfig->StaminaCost);
	CooldownEndTimes.Add(SkillId, Now + SkillConfig->Cooldown);

	UE_LOG(LogTemp, Log, TEXT("[RPG] %s cast skill %s"), *GetNameSafe(OwnerActor), *SkillId);
	return true;
}

float USkillComponent::GetCooldownRemaining(const FString& SkillId) const
{
	const UWorld* World = GetWorld();
	const float* EndTime = CooldownEndTimes.Find(SkillId);
	if (!World || !EndTime)
	{
		return 0.0f;
	}

	return FMath::Max(0.0f, *EndTime - World->GetTimeSeconds());
}

void USkillComponent::ApplyAuthoritativeSkillBook(const FMMOClientSkillBook& NewSkillBook)
{
	AuthoritativeSkillBook = NewSkillBook;
	bAuthoritativeSkillBookActive = true;
	OnAuthoritativeSkillStateChanged.Broadcast();
}

void USkillComponent::ClearAuthoritativeSkillBook()
{
	if (!bAuthoritativeSkillBookActive) return;
	bAuthoritativeSkillBookActive = false;
	AuthoritativeSkillBook = FMMOClientSkillBook{};
	OnAuthoritativeSkillStateChanged.Broadcast();
}

bool USkillComponent::FindLearnedSkill(const int64 SkillId, FMMOClientLearnedSkill& OutSkill) const
{
	OutSkill = FMMOClientLearnedSkill{};
	for (const FMMOClientLearnedSkill& Skill : AuthoritativeSkillBook.LearnedSkills)
	{
		if (Skill.SkillId == SkillId)
		{
			OutSkill = Skill;
			return true;
		}
	}
	return false;
}

float USkillComponent::GetAuthoritativeCooldownRemaining(const int64 SkillId, int64 ServerNowMs) const
{
	if (ServerNowMs <= 0)
	{
		const FDateTime Now = FDateTime::UtcNow();
		ServerNowMs = Now.ToUnixTimestamp() * 1000 + Now.GetMillisecond();
	}
	for (const FMMOClientSkillCooldown& Cooldown : AuthoritativeSkillBook.Cooldowns)
	{
		if (Cooldown.SkillId == SkillId)
		{
			return static_cast<float>(FMath::Max<int64>(0, Cooldown.ReadyAtMs - ServerNowMs)) / 1000.0f;
		}
	}
	return 0.0f;
}

bool USkillComponent::BindSkillToActionBar(const int32 SlotIndex, const int64 SkillId)
{
	if (SlotIndex < 0 || SlotIndex > 255 || SkillId <= 0) return false;
	if (bAuthoritativeSkillBookActive)
	{
		FMMOClientLearnedSkill Learned;
		if (!FindLearnedSkill(SkillId, Learned)) return false;
	}
	for (FMMOClientActionBarSlot& Slot : ActionBarSlots)
	{
		if (Slot.SlotIndex == SlotIndex)
		{
			Slot.SkillId = SkillId;
			return true;
		}
	}
	ActionBarSlots.Add({SlotIndex, SkillId});
	return true;
}

bool USkillComponent::GetActionBarSlot(const int32 SlotIndex, FMMOClientActionBarSlot& OutSlot) const
{
	OutSlot = FMMOClientActionBarSlot{};
	for (const FMMOClientActionBarSlot& Slot : ActionBarSlots)
	{
		if (Slot.SlotIndex == SlotIndex)
		{
			OutSlot = Slot;
			return true;
		}
	}
	return false;
}

bool USkillComponent::RequestAuthoritativeSkillCast(
	const int64 SkillId, const FMMOClientTargetSpec& Target, FString& OutError)
{
	if (!bAuthoritativeSkillBookActive)
	{
		OutError = TEXT("authoritative_skill_book_not_active");
		return false;
	}
	FMMOClientLearnedSkill Learned;
	if (SkillId <= 0 || !FindLearnedSkill(SkillId, Learned))
	{
		OutError = TEXT("skill_not_learned");
		return false;
	}
	if (!IsValidClientTarget(Target))
	{
		OutError = TEXT("skill_target_invalid");
		return false;
	}
	FMMOClientSkillCastIntent Intent;
	Intent.SkillId = SkillId;
	Intent.Target = Target;
	OnAuthoritativeSkillCastRequested.Broadcast(Intent);
	OutError.Reset();
	return true;
}

void USkillComponent::ApplyAuthoritativeSkillCastState(
	const FMMOClientSkillCastState& NewCastState)
{
	if (NewCastState.CastId <= 0 || NewCastState.SkillId <= 0) return;
	if (AuthoritativeSkillCastState.EventSequence != 0
		&& NewCastState.EventSequence != 0
		&& NewCastState.EventSequence < AuthoritativeSkillCastState.EventSequence)
	{
		return;
	}
	AuthoritativeSkillCastState = NewCastState;
	OnAuthoritativeSkillCastStateChanged.Broadcast();
}

void USkillComponent::ClearAuthoritativeSkillCastState()
{
	if (AuthoritativeSkillCastState.CastId == 0) return;
	AuthoritativeSkillCastState = FMMOClientSkillCastState{};
	OnAuthoritativeSkillCastStateChanged.Broadcast();
}

bool USkillComponent::IsAuthoritativeSkillCastActive() const
{
	return AuthoritativeSkillCastState.Phase == EMMOClientSkillCastPhase::Requested
		|| AuthoritativeSkillCastState.Phase == EMMOClientSkillCastPhase::Casting
		|| AuthoritativeSkillCastState.Phase == EMMOClientSkillCastPhase::Channeling;
}

float USkillComponent::GetAuthoritativeSkillCastProgress(int64 ServerNowMs) const
{
	if (AuthoritativeSkillCastState.CastId <= 0) return 0.0f;
	if (!IsAuthoritativeSkillCastActive()) return 1.0f;
	if (AuthoritativeSkillCastState.CompletesAtMs
		<= AuthoritativeSkillCastState.StartedAtMs) return 0.0f;
	if (ServerNowMs <= 0)
	{
		const FDateTime Now = FDateTime::UtcNow();
		ServerNowMs = Now.ToUnixTimestamp() * 1000 + Now.GetMillisecond();
	}
	const double Duration = static_cast<double>(AuthoritativeSkillCastState.CompletesAtMs
		- AuthoritativeSkillCastState.StartedAtMs);
	const double Elapsed = static_cast<double>(ServerNowMs
		- AuthoritativeSkillCastState.StartedAtMs);
	return static_cast<float>(FMath::Clamp(Elapsed / Duration, 0.0, 1.0));
}
