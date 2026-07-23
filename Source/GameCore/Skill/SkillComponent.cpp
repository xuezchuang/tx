#include "Skill/SkillComponent.h"

#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "MMO/MMOCombatStateSubsystem.h"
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
	const bool bSameActor = bAuthoritativeSkillBookActive
		&& AuthoritativeSkillBook.CharacterId == NewSkillBook.CharacterId
		&& AuthoritativeSkillBook.CasterEntityId == NewSkillBook.CasterEntityId;
	const TMap<int64, FMMOClientRuntimeSkillCooldownState> PreviousRuntimeCooldowns =
		bSameActor ? RuntimeCooldownOverlayBySkill
			: TMap<int64, FMMOClientRuntimeSkillCooldownState>{};
	const int32 PreviousRuntimeEnergy = AuthoritativeRemainingSkillEnergy;
	const int64 PreviousRuntimeEnergySequence = bSameActor
		? AuthoritativeSkillEnergyEventSequence : 0;
	const int64 PreviousServerTimestampMs = AuthoritativeServerTimestampAtSyncMs;
	const double PreviousServerSyncSeconds = AuthoritativeServerTimestampSyncSeconds;
	AuthoritativeSkillBook = NewSkillBook;
	AuthoritativeSkillReadyAtMs.Reset();
	for (const FMMOClientSkillCooldown& Cooldown : NewSkillBook.Cooldowns)
	{
		AuthoritativeSkillReadyAtMs.Add(Cooldown.SkillId, Cooldown.ReadyAtMs);
	}
	AuthoritativeGlobalReadyAtMs = NewSkillBook.GlobalCooldownReadyAtMs;
	RuntimeCooldownEventSequenceBySkill.Reset();
	RuntimeCooldownOverlayBySkill.Reset();
	RuntimeGlobalCooldownEventSequence = 0;
	bRuntimeCooldownAuthorityActive = false;
	AuthoritativeServerTimestampAtSyncMs = 0;
	AuthoritativeServerTimestampSyncSeconds = 0.0;
	if (NewSkillBook.ServerTimestampMs > 0)
	{
		AuthoritativeServerTimestampAtSyncMs = NewSkillBook.ServerTimestampMs;
		AuthoritativeServerTimestampSyncSeconds = FPlatformTime::Seconds();
	}
	AuthoritativeRemainingSkillEnergy = NewSkillBook.RemainingSkillEnergy;
	AuthoritativeSkillEnergyEventSequence = 0;
	for (const TPair<int64, FMMOClientRuntimeSkillCooldownState>& Pair :
		PreviousRuntimeCooldowns)
	{
		const FMMOClientRuntimeSkillCooldownState& RuntimeCooldown = Pair.Value;
		const FMMOClientLearnedSkill* Learned =
			NewSkillBook.LearnedSkills.FindByPredicate(
				[&RuntimeCooldown](const FMMOClientLearnedSkill& Skill)
				{
					return Skill.SkillId == RuntimeCooldown.SkillId;
				});
		if (!Learned || Learned->Level != RuntimeCooldown.SkillLevel
			|| RuntimeCooldown.Source.EntityId != NewSkillBook.CasterEntityId)
		{
			continue;
		}
		RuntimeCooldownOverlayBySkill.Add(Pair.Key, RuntimeCooldown);
		RuntimeCooldownEventSequenceBySkill.Add(
			Pair.Key, RuntimeCooldown.EventSequence);
		AuthoritativeSkillReadyAtMs.Add(Pair.Key, RuntimeCooldown.ReadyAtMs);
		if (RuntimeCooldown.EventSequence >= RuntimeGlobalCooldownEventSequence)
		{
			RuntimeGlobalCooldownEventSequence = RuntimeCooldown.EventSequence;
			AuthoritativeGlobalReadyAtMs = RuntimeCooldown.GlobalReadyAtMs;
		}
	}
	bRuntimeCooldownAuthorityActive = !RuntimeCooldownOverlayBySkill.IsEmpty();
	if (PreviousRuntimeEnergySequence > 0)
	{
		AuthoritativeRemainingSkillEnergy = PreviousRuntimeEnergy;
		AuthoritativeSkillEnergyEventSequence = PreviousRuntimeEnergySequence;
	}
	if ((bRuntimeCooldownAuthorityActive || PreviousRuntimeEnergySequence > 0)
		&& PreviousServerTimestampMs > AuthoritativeServerTimestampAtSyncMs)
	{
		AuthoritativeServerTimestampAtSyncMs = PreviousServerTimestampMs;
		AuthoritativeServerTimestampSyncSeconds = PreviousServerSyncSeconds;
	}
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UConfigManager* Config = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	ActionBarSlots.RemoveAll([&NewSkillBook, Config](const FMMOClientActionBarSlot& Slot)
	{
		const bool bLearned = NewSkillBook.LearnedSkills.ContainsByPredicate(
			[&Slot](const FMMOClientLearnedSkill& Learned)
			{
				return Learned.SkillId == Slot.SkillId;
			});
		if (!bLearned) return true;
		const FYijianSkillDefinition* Definition = Config
			? Config->GetYijianSkillConfigByNumericId(Slot.SkillId) : nullptr;
		return Config && (!Definition || Definition->IsPassive()
			|| !Definition->IsRuntimeFullyExecutable());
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
	RuntimeCooldownEventSequenceBySkill.Reset();
	RuntimeCooldownOverlayBySkill.Reset();
	RuntimeGlobalCooldownEventSequence = 0;
	bRuntimeCooldownAuthorityActive = false;
	AuthoritativeServerTimestampAtSyncMs = 0;
	AuthoritativeServerTimestampSyncSeconds = 0.0;
	AuthoritativeRemainingSkillEnergy = -1;
	AuthoritativeSkillEnergyEventSequence = 0;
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
		if (ServerTimestampMs >= AuthoritativeServerTimestampAtSyncMs)
		{
			AuthoritativeServerTimestampAtSyncMs = ServerTimestampMs;
			AuthoritativeServerTimestampSyncSeconds = FPlatformTime::Seconds();
		}
	}
	if (!bRuntimeCooldownAuthorityActive
		&& AuthoritativeSkillEnergyEventSequence == 0
		&& RemainingSkillEnergy >= 0)
		SetAuthoritativeSkillEnergy(RemainingSkillEnergy, ServerTimestampMs, 0);
	if (!bRuntimeCooldownAuthorityActive)
	{
		int64& StoredSkillReadyAt = AuthoritativeSkillReadyAtMs.FindOrAdd(SkillId);
		StoredSkillReadyAt = FMath::Max(StoredSkillReadyAt, SkillReadyAtMs);
		AuthoritativeGlobalReadyAtMs = FMath::Max(
			AuthoritativeGlobalReadyAtMs, GlobalReadyAtMs);
	}
	OnAuthoritativeSkillStateChanged.Broadcast();
}

bool USkillComponent::ApplyAuthoritativeRuntimeCooldown(
	const FMMOClientRuntimeSkillCooldownState& RuntimeCooldown)
{
	if (!bAuthoritativeSkillBookActive
		|| RuntimeCooldown.EventSequence <= 0
		|| RuntimeCooldown.SkillId <= 0
		|| RuntimeCooldown.SkillLevel <= 0
		|| RuntimeCooldown.Source.Kind != EMMOClientEntityKind::Player
		|| RuntimeCooldown.Source.EntityId <= 0
		|| RuntimeCooldown.Source.EntityId
			!= AuthoritativeSkillBook.CasterEntityId
		|| RuntimeCooldown.ReadyAtMs < 0
		|| RuntimeCooldown.NextChargeAtMs < 0
		|| RuntimeCooldown.GlobalReadyAtMs < 0
		|| RuntimeCooldown.ServerTimestampMs <= 0
		|| RuntimeCooldown.AvailableCharges < 0
		|| RuntimeCooldown.MaximumCharges <= 0
		|| RuntimeCooldown.AvailableCharges > RuntimeCooldown.MaximumCharges)
	{
		return false;
	}
	const FMMOClientLearnedSkill* Learned =
		AuthoritativeSkillBook.LearnedSkills.FindByPredicate(
			[&RuntimeCooldown](const FMMOClientLearnedSkill& Skill)
			{
				return Skill.SkillId == RuntimeCooldown.SkillId;
			});
	if (!Learned || Learned->Level != RuntimeCooldown.SkillLevel) return false;
	const int64 PreviousSequence =
		RuntimeCooldownEventSequenceBySkill.FindRef(RuntimeCooldown.SkillId);
	if (RuntimeCooldown.EventSequence <= PreviousSequence) return false;

	RuntimeCooldownEventSequenceBySkill.Add(
		RuntimeCooldown.SkillId, RuntimeCooldown.EventSequence);
	RuntimeCooldownOverlayBySkill.Add(
		RuntimeCooldown.SkillId, RuntimeCooldown);
	AuthoritativeSkillReadyAtMs.Add(
		RuntimeCooldown.SkillId, RuntimeCooldown.ReadyAtMs);
	if (RuntimeCooldown.EventSequence >= RuntimeGlobalCooldownEventSequence)
	{
		RuntimeGlobalCooldownEventSequence = RuntimeCooldown.EventSequence;
		AuthoritativeGlobalReadyAtMs = RuntimeCooldown.GlobalReadyAtMs;
	}
	bRuntimeCooldownAuthorityActive = true;
	if (RuntimeCooldown.ServerTimestampMs >= AuthoritativeServerTimestampAtSyncMs)
	{
		AuthoritativeServerTimestampAtSyncMs = RuntimeCooldown.ServerTimestampMs;
		AuthoritativeServerTimestampSyncSeconds = FPlatformTime::Seconds();
	}
	OnAuthoritativeSkillStateChanged.Broadcast();
	return true;
}

void USkillComponent::ClearAuthoritativeRuntimeCooldowns()
{
	const bool bHadCooldownState = bRuntimeCooldownAuthorityActive
		|| !RuntimeCooldownEventSequenceBySkill.IsEmpty()
		|| !RuntimeCooldownOverlayBySkill.IsEmpty()
		|| RuntimeGlobalCooldownEventSequence != 0
		|| !AuthoritativeSkillReadyAtMs.IsEmpty()
		|| AuthoritativeGlobalReadyAtMs != 0;
	RuntimeCooldownEventSequenceBySkill.Reset();
	RuntimeCooldownOverlayBySkill.Reset();
	RuntimeGlobalCooldownEventSequence = 0;
	bRuntimeCooldownAuthorityActive = false;
	AuthoritativeSkillReadyAtMs.Reset();
	AuthoritativeGlobalReadyAtMs = 0;
	if (bHadCooldownState) OnAuthoritativeSkillStateChanged.Broadcast();
}

void USkillComponent::ClearAuthoritativeRuntimeEnergy()
{
	const bool bHadRuntimeEnergy = AuthoritativeSkillEnergyEventSequence != 0
		|| AuthoritativeRemainingSkillEnergy >= 0;
	AuthoritativeSkillEnergyEventSequence = 0;
	AuthoritativeRemainingSkillEnergy = -1;
	if (bHadRuntimeEnergy) OnAuthoritativeSkillStateChanged.Broadcast();
}

void USkillComponent::ApplyAuthoritativeSkillEnergy(
	const int32 RemainingSkillEnergy, const int64 ServerTimestampMs,
	const int64 EventSequence)
{
	if (SetAuthoritativeSkillEnergy(
		RemainingSkillEnergy, ServerTimestampMs, EventSequence))
	{
		OnAuthoritativeSkillStateChanged.Broadcast();
	}
}

bool USkillComponent::SetAuthoritativeSkillEnergy(
	const int32 RemainingSkillEnergy, const int64 ServerTimestampMs,
	const int64 EventSequence)
{
	if (RemainingSkillEnergy < 0 || ServerTimestampMs < 0 || EventSequence < 0)
	{
		return false;
	}
	if (EventSequence > 0 && AuthoritativeSkillEnergyEventSequence > 0
		&& EventSequence < AuthoritativeSkillEnergyEventSequence)
	{
		return false;
	}
	if (EventSequence == 0 && AuthoritativeServerTimestampAtSyncMs > 0
		&& (ServerTimestampMs <= 0
			|| ServerTimestampMs < AuthoritativeServerTimestampAtSyncMs))
	{
		return false;
	}
	if (ServerTimestampMs > 0
		&& ServerTimestampMs >= AuthoritativeServerTimestampAtSyncMs)
	{
		AuthoritativeServerTimestampAtSyncMs = ServerTimestampMs;
		AuthoritativeServerTimestampSyncSeconds = FPlatformTime::Seconds();
	}
	if (EventSequence > 0)
	{
		AuthoritativeSkillEnergyEventSequence = EventSequence;
	}
	AuthoritativeRemainingSkillEnergy = RemainingSkillEnergy;
	if (bAuthoritativeSkillBookActive && EventSequence == 0)
	{
		AuthoritativeSkillBook.RemainingSkillEnergy = RemainingSkillEnergy;
		if (ServerTimestampMs > 0)
		{
			AuthoritativeSkillBook.ServerTimestampMs = FMath::Max(
				AuthoritativeSkillBook.ServerTimestampMs, ServerTimestampMs);
		}
	}
	return true;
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
	if (SlotIndex < 0 || SlotIndex >= ActionBarSlotCount
		|| !IsActionBarSkillEligible(SkillId)) return false;
	ActionBarSlots.RemoveAll([SlotIndex, SkillId](const FMMOClientActionBarSlot& Slot)
	{
		return Slot.SkillId == SkillId && Slot.SlotIndex != SlotIndex;
	});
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

bool USkillComponent::IsActionBarSkillEligible(const int64 SkillId) const
{
	if (SkillId <= 0) return false;
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UConfigManager* Config = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const FYijianSkillDefinition* Definition = Config
		? Config->GetYijianSkillConfigByNumericId(SkillId) : nullptr;
	if (Config && (!Definition || Definition->IsPassive()
		|| !Definition->IsRuntimeFullyExecutable())) return false;
	if (bAuthoritativeSkillBookActive)
	{
		FMMOClientLearnedSkill Learned;
		if (!FindLearnedSkill(SkillId, Learned)) return false;
	}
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

bool USkillComponent::FindAuthoritativeSkillCooldown(
	const int64 SkillId, FMMOClientSkillCooldown& OutCooldown) const
{
	OutCooldown = FMMOClientSkillCooldown{};
	if (!bAuthoritativeSkillBookActive || SkillId <= 0)
	{
		return false;
	}
	if (const FMMOClientRuntimeSkillCooldownState* RuntimeCooldown =
		RuntimeCooldownOverlayBySkill.Find(SkillId))
	{
		OutCooldown.SkillId = RuntimeCooldown->SkillId;
		OutCooldown.CooldownGroupId = RuntimeCooldown->CooldownGroupId;
		OutCooldown.AvailableCharges = RuntimeCooldown->AvailableCharges;
		OutCooldown.MaximumCharges = RuntimeCooldown->MaximumCharges;
		OutCooldown.ReadyAtMs = RuntimeCooldown->ReadyAtMs;
		OutCooldown.NextChargeAtMs = RuntimeCooldown->NextChargeAtMs;
		return true;
	}
	for (const FMMOClientSkillCooldown& Cooldown : AuthoritativeSkillBook.Cooldowns)
	{
		if (Cooldown.SkillId == SkillId)
		{
			OutCooldown = Cooldown;
			// CMD_3010 cast results are an authoritative, newer view of the
			// ordinary ready-at timestamp.  Preserve charge fields from the
			// skill-book snapshot, but never let readiness bypass the merged
			// cooldown used by the legacy getter.
			if (const int64* MergedReadyAtMs =
				AuthoritativeSkillReadyAtMs.Find(SkillId))
			{
				OutCooldown.ReadyAtMs = *MergedReadyAtMs;
			}
			return true;
		}
	}
	return false;
}

FMMOClientAuthoritativeSkillReadiness
USkillComponent::EvaluateAuthoritativeSkillReadiness(
	const int64 SkillId,
	const int32 RequiredSkillEnergy,
	int64 ServerNowMs) const
{
	FMMOClientAuthoritativeSkillReadiness Result;
	Result.SkillId = SkillId;
	Result.RequiredSkillEnergy = RequiredSkillEnergy;
	Result.RemainingSkillEnergy = AuthoritativeRemainingSkillEnergy;
	if (!bAuthoritativeSkillBookActive)
	{
		Result.FailureReason = TEXT("skill_book_not_ready");
		return Result;
	}
	FMMOClientLearnedSkill Learned;
	if (SkillId <= 0 || !FindLearnedSkill(SkillId, Learned))
	{
		Result.FailureReason = TEXT("skill_not_learned");
		return Result;
	}
	if (RequiredSkillEnergy < 0)
	{
		Result.FailureReason = TEXT("skill_energy_cost_invalid");
		return Result;
	}

	FMMOClientSkillCooldown Cooldown;
	if (!FindAuthoritativeSkillCooldown(SkillId, Cooldown)
		|| Cooldown.MaximumCharges <= 0
		|| Cooldown.AvailableCharges < 0
		|| Cooldown.AvailableCharges > Cooldown.MaximumCharges
		|| Cooldown.ReadyAtMs < 0
		|| Cooldown.NextChargeAtMs < 0)
	{
		Result.FailureReason = TEXT("skill_cooldown_state_not_ready");
		return Result;
	}

	ServerNowMs = ResolveAuthoritativeServerNowMs(ServerNowMs);
	Result.bCooldownStateKnown = true;
	Result.bSkillEnergyKnown = AuthoritativeRemainingSkillEnergy >= 0;
	Result.bHasEnoughSkillEnergy = Result.bSkillEnergyKnown
		&& AuthoritativeRemainingSkillEnergy >= RequiredSkillEnergy;
	Result.AvailableCharges = Cooldown.AvailableCharges;
	Result.MaximumCharges = Cooldown.MaximumCharges;
	Result.bHasAvailableCharge = Cooldown.AvailableCharges > 0;
	Result.SkillCooldownRemainingSeconds = static_cast<float>(
		FMath::Max<int64>(0, Cooldown.ReadyAtMs - ServerNowMs)) / 1000.0f;
	Result.GlobalCooldownRemainingSeconds = static_cast<float>(
		FMath::Max<int64>(0, AuthoritativeGlobalReadyAtMs - ServerNowMs)) / 1000.0f;
	Result.NextChargeRemainingSeconds = Cooldown.AvailableCharges
		< Cooldown.MaximumCharges
		? static_cast<float>(FMath::Max<int64>(
			0, Cooldown.NextChargeAtMs - ServerNowMs)) / 1000.0f
		: 0.0f;
	const float ChargeBlock = Result.bHasAvailableCharge
		? 0.0f : Result.NextChargeRemainingSeconds;
	Result.BlockingRemainingSeconds = FMath::Max3(
		Result.SkillCooldownRemainingSeconds,
		Result.GlobalCooldownRemainingSeconds,
		ChargeBlock);

	if (!Result.bSkillEnergyKnown)
	{
		Result.FailureReason = TEXT("skill_energy_not_ready");
	}
	else if (!Result.bHasEnoughSkillEnergy)
	{
		Result.FailureReason = TEXT("skill_energy_insufficient");
	}
	else if (!Result.bHasAvailableCharge)
	{
		Result.FailureReason = TEXT("skill_charges_empty");
	}
	else if (Result.SkillCooldownRemainingSeconds > KINDA_SMALL_NUMBER)
	{
		Result.FailureReason = TEXT("skill_cooldown_active");
	}
	else if (Result.GlobalCooldownRemainingSeconds > KINDA_SMALL_NUMBER)
	{
		Result.FailureReason = TEXT("skill_global_cooldown_active");
	}
	else
	{
		Result.bCanRequestCast = true;
	}
	return Result;
}

void USkillComponent::ReplaceActionBarBindings(
	const TArray<FMMOClientActionBarSlot>& NewBindings)
{
	TArray<FMMOClientActionBarSlot> Replacement;
	Replacement.Reserve(FMath::Min(NewBindings.Num(), ActionBarSlotCount));
	TSet<int32> SeenSlots;
	TSet<int64> SeenSkills;
	for (const FMMOClientActionBarSlot& Binding : NewBindings)
	{
		if (Binding.SlotIndex < 0 || Binding.SlotIndex >= ActionBarSlotCount
			|| SeenSlots.Contains(Binding.SlotIndex)
			|| SeenSkills.Contains(Binding.SkillId)
			|| !IsActionBarSkillEligible(Binding.SkillId))
		{
			continue;
		}
		SeenSlots.Add(Binding.SlotIndex);
		SeenSkills.Add(Binding.SkillId);
		Replacement.Add(Binding);
	}
	Replacement.Sort([](const FMMOClientActionBarSlot& Left,
		const FMMOClientActionBarSlot& Right)
	{
		return Left.SlotIndex < Right.SlotIndex;
	});
	ActionBarSlots = MoveTemp(Replacement);
}

void USkillComponent::ClearActionBarBindings()
{
	ActionBarSlots.Reset();
}

bool USkillComponent::RequestAuthoritativeSkillCast(
	const int64 SkillId, const FMMOClientTargetSpec& Target, FString& OutError)
{
	if (!bAuthoritativeSkillBookActive)
	{
		OutError = TEXT("skill_book_not_ready");
		return false;
	}
	FMMOClientLearnedSkill Learned;
	if (SkillId <= 0 || !FindLearnedSkill(SkillId, Learned))
	{
		OutError = TEXT("skill_not_learned");
		return false;
	}
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UConfigManager* Config = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const FYijianSkillDefinition* Definition = Config
		? Config->GetYijianSkillConfigByNumericId(SkillId) : nullptr;
	if (Config && (!Definition || Definition->IsPassive()))
	{
		OutError = TEXT("skill_not_active");
		return false;
	}
	if (Definition && !Definition->IsRuntimeFullyExecutable())
	{
		OutError = TEXT("skill_data_not_confirmed");
		return false;
	}
	const FYijianSkillLevelConfig* ActiveLevel = Definition
		? Definition->FindLevel(Learned.Level) : nullptr;
	const int32 RequiredSkillEnergy = ActiveLevel
		? ActiveLevel->SkillEnergyCost : 0;
	const FMMOClientAuthoritativeSkillReadiness Readiness =
		EvaluateAuthoritativeSkillReadiness(SkillId, RequiredSkillEnergy);
	if (!Readiness.bCanRequestCast)
	{
		OutError = Readiness.FailureReason;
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
