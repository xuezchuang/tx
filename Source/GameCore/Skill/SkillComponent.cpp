#include "Skill/SkillComponent.h"

#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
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
	const FYijianSkillDefinition* RichSkill = ConfigManager
		? ConfigManager->GetYijianSkillConfig(SkillId) : nullptr;
	if (!SkillConfig)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RPG] Skill config not found: %s"), *SkillId);
		return false;
	}
	if (RichSkill && RichSkill->IsPassive())
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Passive skill cannot be cast: %s"), *SkillId);
		return false;
	}
	if (RichSkill)
	{
		const FYijianSkillLevelConfig* Level = RichSkill->GetReferenceLevelDefinition();
		if (!Level || !Level->DamageValuesFinal)
		{
			UE_LOG(LogTemp, Log,
				TEXT("[RPG] Local damage execution is disabled until %s tuning is final."),
				*SkillId);
			return false;
		}
	}

	const float Now = World->GetTimeSeconds();
	if (GlobalCooldownEndTime > Now)
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Global skill recovery remaining %.2f"),
			GlobalCooldownEndTime - Now);
		return false;
	}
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
	if (RichSkill)
	{
		if (const FYijianSkillLevelConfig* Level = RichSkill->GetReferenceLevelDefinition())
		{
			GlobalCooldownEndTime = Now + static_cast<float>(Level->GlobalCooldownMs) / 1000.0f;
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[RPG] %s cast skill %s"), *GetNameSafe(OwnerActor), *SkillId);
	return true;
}

float USkillComponent::GetGlobalCooldownRemaining() const
{
	const UWorld* World = GetWorld();
	return World ? FMath::Max(0.0f, GlobalCooldownEndTime - World->GetTimeSeconds()) : 0.0f;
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
	AuthoritativeSkillReadyAtMs.Reset();
	for (const FMMOClientSkillCooldown& Cooldown : NewSkillBook.Cooldowns)
	{
		AuthoritativeSkillReadyAtMs.Add(Cooldown.SkillId, Cooldown.ReadyAtMs);
	}
	AuthoritativeGlobalReadyAtMs = NewSkillBook.GlobalCooldownReadyAtMs;
	if (NewSkillBook.ServerTimestampMs > 0)
	{
		AuthoritativeServerTimestampAtSyncMs = NewSkillBook.ServerTimestampMs;
		AuthoritativeServerTimestampSyncSeconds = FPlatformTime::Seconds();
	}
	AuthoritativeRemainingSkillEnergy = NewSkillBook.RemainingSkillEnergy;
	ActionBarSlots.RemoveAll([&NewSkillBook](const FMMOClientActionBarSlot& Slot)
	{
		return !NewSkillBook.LearnedSkills.ContainsByPredicate(
			[&Slot](const FMMOClientLearnedSkill& Learned)
			{
				return Learned.SkillId == Slot.SkillId;
			});
	});
	bAuthoritativeSkillBookActive = true;
	OnAuthoritativeSkillStateChanged.Broadcast();
}

void USkillComponent::ClearAuthoritativeSkillBook()
{
	const bool bHadState = bAuthoritativeSkillBookActive
		|| !AuthoritativeSkillReadyAtMs.IsEmpty()
		|| AuthoritativeGlobalReadyAtMs != 0
		|| AuthoritativeServerTimestampAtSyncMs != 0
		|| AuthoritativeRemainingSkillEnergy >= 0;
	bAuthoritativeSkillBookActive = false;
	AuthoritativeSkillBook = FMMOClientSkillBook{};
	AuthoritativeSkillReadyAtMs.Reset();
	AuthoritativeGlobalReadyAtMs = 0;
	AuthoritativeServerTimestampAtSyncMs = 0;
	AuthoritativeServerTimestampSyncSeconds = 0.0;
	AuthoritativeRemainingSkillEnergy = -1;
	if (bHadState) OnAuthoritativeSkillStateChanged.Broadcast();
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
	ServerNowMs = ResolveAuthoritativeServerNowMs(ServerNowMs);
	int64 ReadyAtMs = 0;
	if (const int64* LiveReadyAtMs = AuthoritativeSkillReadyAtMs.Find(SkillId))
	{
		ReadyAtMs = *LiveReadyAtMs;
	}
	for (const FMMOClientSkillCooldown& Cooldown : AuthoritativeSkillBook.Cooldowns)
	{
		if (Cooldown.SkillId == SkillId)
		{
			ReadyAtMs = FMath::Max(ReadyAtMs, Cooldown.ReadyAtMs);
			break;
		}
	}
	return static_cast<float>(FMath::Max<int64>(0, ReadyAtMs - ServerNowMs)) / 1000.0f;
}

float USkillComponent::GetAuthoritativeGlobalCooldownRemaining(int64 ServerNowMs) const
{
	ServerNowMs = ResolveAuthoritativeServerNowMs(ServerNowMs);
	return static_cast<float>(FMath::Max<int64>(0,
		AuthoritativeGlobalReadyAtMs - ServerNowMs)) / 1000.0f;
}

void USkillComponent::ApplyAuthoritativeCooldownResult(
	const int64 SkillId, const int64 SkillReadyAtMs, const int64 GlobalReadyAtMs,
	const int64 ServerTimestampMs, const int32 RemainingSkillEnergy)
{
	if (SkillId <= 0 || SkillReadyAtMs < 0 || GlobalReadyAtMs < 0) return;
	if (ServerTimestampMs > 0)
	{
		AuthoritativeServerTimestampAtSyncMs = ServerTimestampMs;
		AuthoritativeServerTimestampSyncSeconds = FPlatformTime::Seconds();
	}
	if (RemainingSkillEnergy >= 0)
	{
		AuthoritativeRemainingSkillEnergy = RemainingSkillEnergy;
	}
	int64& StoredSkillReadyAt = AuthoritativeSkillReadyAtMs.FindOrAdd(SkillId);
	StoredSkillReadyAt = FMath::Max(StoredSkillReadyAt, SkillReadyAtMs);
	AuthoritativeGlobalReadyAtMs = FMath::Max(
		AuthoritativeGlobalReadyAtMs, GlobalReadyAtMs);
	OnAuthoritativeSkillStateChanged.Broadcast();
}

int64 USkillComponent::ResolveAuthoritativeServerNowMs(const int64 ExplicitServerNowMs) const
{
	if (ExplicitServerNowMs > 0) return ExplicitServerNowMs;
	if (AuthoritativeServerTimestampAtSyncMs > 0)
	{
		const double ElapsedMs = FMath::Max(
			0.0, FPlatformTime::Seconds() - AuthoritativeServerTimestampSyncSeconds) * 1000.0;
		return AuthoritativeServerTimestampAtSyncMs
			+ FMath::RoundToInt64(ElapsedMs);
	}
	const FDateTime Now = FDateTime::UtcNow();
	return Now.ToUnixTimestamp() * 1000 + Now.GetMillisecond();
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
	FMMOClientLearnedSkill Learned;
	if (SkillId <= 0 || (bAuthoritativeSkillBookActive && !FindLearnedSkill(SkillId, Learned)))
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
	ServerNowMs = ResolveAuthoritativeServerNowMs(ServerNowMs);
	const double Duration = static_cast<double>(AuthoritativeSkillCastState.CompletesAtMs
		- AuthoritativeSkillCastState.StartedAtMs);
	const double Elapsed = static_cast<double>(ServerNowMs
		- AuthoritativeSkillCastState.StartedAtMs);
	return static_cast<float>(FMath::Clamp(Elapsed / Duration, 0.0, 1.0));
}
