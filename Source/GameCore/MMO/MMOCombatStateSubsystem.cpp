#include "MMO/MMOCombatStateSubsystem.h"

#include <algorithm>
#include <cmath>

DEFINE_LOG_CATEGORY_STATIC(LogMMOCombatState, Log, All);

namespace
{
	bool ToCombatInt64(const std::uint64_t Value, int64& OutValue)
	{
		if (Value > static_cast<std::uint64_t>(MAX_int64)) return false;
		OutValue = static_cast<int64>(Value);
		return true;
	}

	bool ToCombatEntityRef(const mmo::EntityRef& Source, FMMOClientEntityRef& OutValue)
	{
		return ToCombatInt64(Source.id.value, OutValue.EntityId)
			&& (Source.id.isValid() || Source.kind == mmo::EntityKind::Unknown)
			&& static_cast<std::uint8_t>(Source.kind)
				<= static_cast<std::uint8_t>(mmo::EntityKind::Projectile)
			&& (OutValue.Kind = static_cast<EMMOClientEntityKind>(Source.kind), true);
	}

	bool IsFiniteNonNegative(const double Value)
	{
		return std::isfinite(Value) && Value >= 0.0;
	}

	bool IsKnownAttributeType(const mmo::AttributeType Type)
	{
		switch (Type)
		{
		case mmo::AttributeType::Strength:
		case mmo::AttributeType::Agility:
		case mmo::AttributeType::Stamina:
		case mmo::AttributeType::Intellect:
		case mmo::AttributeType::Spirit:
		case mmo::AttributeType::MaxHealth:
		case mmo::AttributeType::MaxMana:
		case mmo::AttributeType::MaxRage:
		case mmo::AttributeType::MaxEnergy:
		case mmo::AttributeType::MaxStamina:
		case mmo::AttributeType::PhysicalAttack:
		case mmo::AttributeType::SpellPower:
		case mmo::AttributeType::HealingPower:
		case mmo::AttributeType::Armor:
		case mmo::AttributeType::MagicResistance:
		case mmo::AttributeType::HitRating:
		case mmo::AttributeType::CriticalRating:
		case mmo::AttributeType::HasteRating:
		case mmo::AttributeType::ExpertiseRating:
		case mmo::AttributeType::ArmorPenetration:
		case mmo::AttributeType::SpellPenetration:
		case mmo::AttributeType::DodgeRating:
		case mmo::AttributeType::ParryRating:
		case mmo::AttributeType::BlockRating:
		case mmo::AttributeType::Resilience:
		case mmo::AttributeType::Tenacity:
		case mmo::AttributeType::MoveSpeed:
		case mmo::AttributeType::AttackSpeed:
		case mmo::AttributeType::CastSpeed:
		case mmo::AttributeType::CooldownReduction:
		case mmo::AttributeType::LifeSteal:
		case mmo::AttributeType::HealthRegen:
		case mmo::AttributeType::ManaRegen:
		case mmo::AttributeType::StaminaRegen:
			return true;
		default:
			return false;
		}
	}

	bool IsKnownResourceType(const mmo::ResourceType Type)
	{
		const auto Value = static_cast<std::uint8_t>(Type);
		return Value <= static_cast<std::uint8_t>(mmo::ResourceType::Chi)
			|| Type == mmo::ResourceType::Custom;
	}

	bool ToTargetSpec(const mmo::TargetSpec& Source, FMMOClientTargetSpec& OutValue)
	{
		if (static_cast<std::uint8_t>(Source.kind)
			> static_cast<std::uint8_t>(mmo::TargetKind::Direction)
			|| !ToCombatEntityRef(Source.entity, OutValue.Entity))
		{
			return false;
		}
		const double Values[] = {
			Source.position_centimeters.x, Source.position_centimeters.y,
			Source.position_centimeters.z, Source.direction.x,
			Source.direction.y, Source.direction.z};
		for (const double Value : Values)
		{
			if (!std::isfinite(Value)) return false;
		}
		if (Source.kind == mmo::TargetKind::Entity && !Source.entity.id.isValid()) return false;
		if (Source.kind == mmo::TargetKind::Direction)
		{
			const double LengthSquared = Source.direction.x * Source.direction.x
				+ Source.direction.y * Source.direction.y
				+ Source.direction.z * Source.direction.z;
			if (LengthSquared <= UE_DOUBLE_SMALL_NUMBER) return false;
		}
		OutValue.Kind = static_cast<EMMOClientTargetKind>(Source.kind);
		OutValue.Location = FVector(Source.position_centimeters.x,
			Source.position_centimeters.y, Source.position_centimeters.z);
		OutValue.Direction = FVector(Source.direction.x, Source.direction.y, Source.direction.z);
		return true;
	}

	bool BuildSkillCastView(const mmo::SkillCastInstance& Source,
		FMMOClientSkillCastState& OutValue, FString& OutError)
	{
		if (!Source.cast_id.isValid() || !Source.caster.id.isValid()
			|| !Source.skill_id.isValid() || Source.skill_level == 0
			|| !ToCombatInt64(Source.cast_id.value, OutValue.CastId)
			|| !ToCombatInt64(Source.request_id.value, OutValue.RequestId)
			|| !ToCombatEntityRef(Source.caster, OutValue.Caster)
			|| !ToCombatInt64(Source.skill_id.value, OutValue.SkillId)
			|| !ToTargetSpec(Source.target, OutValue.Target)
			|| Source.phase == mmo::SkillCastPhase::Uninitialized
			|| static_cast<std::uint8_t>(Source.phase)
				> static_cast<std::uint8_t>(mmo::SkillCastPhase::Rejected)
			|| Source.started_at_ms < 0 || Source.completes_at_ms < 0
			|| Source.next_channel_tick_at_ms < 0
			|| (Source.started_at_ms != 0 && Source.completes_at_ms != 0
				&& Source.completes_at_ms < Source.started_at_ms))
		{
			OutError = TEXT("skill_cast_state_invalid");
			return false;
		}
		OutValue.SkillLevel = Source.skill_level;
		OutValue.Phase = static_cast<EMMOClientSkillCastPhase>(Source.phase);
		OutValue.StartedAtMs = Source.started_at_ms;
		OutValue.CompletesAtMs = Source.completes_at_ms;
		OutValue.NextChannelTickAtMs = Source.next_channel_tick_at_ms;
		return true;
	}

	bool BuildMonsterView(const mmo::MonsterInstanceState& Source,
		FMMOClientMonsterInstance& OutValue, FString& OutError)
	{
		if (!Source.entity_id.isValid() || !Source.definition_id.isValid()
			|| Source.revision == 0
			|| static_cast<std::uint8_t>(Source.life_state)
				> static_cast<std::uint8_t>(mmo::MonsterLifeState::Despawning)
			|| !ToCombatInt64(Source.entity_id.value, OutValue.EntityId)
			|| !ToCombatInt64(Source.definition_id.value, OutValue.DefinitionId)
			|| !ToCombatInt64(Source.spawn_id.value, OutValue.SpawnId)
			|| !ToCombatInt64(Source.revision, OutValue.Revision)
			|| !ToCombatEntityRef(Source.current_target, OutValue.CurrentTarget))
		{
			OutError = TEXT("monster_identity_or_revision_invalid");
			return false;
		}
		if (Source.level > static_cast<std::uint32_t>(MAX_int32))
		{
			OutError = TEXT("monster_level_out_of_client_range");
			return false;
		}
		const mmo::Transform& Transform = Source.world_position.transform;
		const double Values[] = {
			Transform.position_centimeters.x, Transform.position_centimeters.y,
			Transform.position_centimeters.z, Transform.rotation.pitch,
			Transform.rotation.yaw, Transform.rotation.roll};
		for (const double Value : Values)
		{
			if (!std::isfinite(Value))
			{
				OutError = TEXT("monster_transform_invalid");
				return false;
			}
		}

		OutValue.Level = static_cast<int32>(Source.level);
		OutValue.LifeState = static_cast<EMMOClientMonsterLifeState>(Source.life_state);
		OutValue.Location = FVector(Transform.position_centimeters.x,
			Transform.position_centimeters.y, Transform.position_centimeters.z);
		OutValue.Rotation = FRotator(Transform.rotation.pitch,
			Transform.rotation.yaw, Transform.rotation.roll);
		OutValue.SpawnedAtMs = Source.spawned_at_ms;
		OutValue.DiedAtMs = Source.died_at_ms;
		for (const mmo::AttributeValue& Attribute : Source.attributes.values)
		{
			if (!IsKnownAttributeType(Attribute.type)
				|| !std::isfinite(Attribute.base_value) || !std::isfinite(Attribute.flat_bonus)
				|| !std::isfinite(Attribute.percent_bonus) || !std::isfinite(Attribute.final_value))
			{
				OutError = TEXT("monster_attribute_invalid");
				return false;
			}
			FMMOClientAttributeValue ClientAttribute;
			ClientAttribute.Attribute = static_cast<EMMOClientAttributeType>(Attribute.type);
			ClientAttribute.BaseValue = Attribute.base_value;
			ClientAttribute.FlatBonus = Attribute.flat_bonus;
			ClientAttribute.PercentBonus = Attribute.percent_bonus;
			ClientAttribute.FinalValue = Attribute.final_value;
			OutValue.Attributes.Add(ClientAttribute);
		}
		for (const mmo::ResourcePool& Resource : Source.resources)
		{
			if (!IsKnownResourceType(Resource.type)
				|| !IsFiniteNonNegative(Resource.current)
				|| !IsFiniteNonNegative(Resource.maximum)
				|| !std::isfinite(Resource.regeneration_per_second)
				|| Resource.current > Resource.maximum)
			{
				OutError = TEXT("monster_resource_invalid");
				return false;
			}
			FMMOClientResourcePool ClientResource;
			ClientResource.Type = static_cast<EMMOClientResourceType>(Resource.type);
			ClientResource.Current = Resource.current;
			ClientResource.Maximum = Resource.maximum;
			ClientResource.RegenerationPerSecond = Resource.regeneration_per_second;
			OutValue.Resources.Add(ClientResource);
		}
		return true;
	}
}

void UMMOCombatStateSubsystem::Deinitialize()
{
	ClearAuthoritativeCombatState();
	Super::Deinitialize();
}

bool UMMOCombatStateSubsystem::ApplyMonsterSnapshot(
	const mmo::MonsterInstanceState& Snapshot, FString& OutError)
{
	FMMOClientMonsterInstance View;
	if (!BuildMonsterView(Snapshot, View, OutError)) return false;
	if (const int32* Index = MonsterIndexByEntityId.Find(View.EntityId))
	{
		if (Monsters[*Index].Revision != 0 && View.Revision != 0
			&& View.Revision < Monsters[*Index].Revision)
		{
			OutError = TEXT("monster_revision_regressed");
			return false;
		}
		Monsters[*Index] = MoveTemp(View);
	}
	else
	{
		Monsters.Add(MoveTemp(View));
		RebuildMonsterIndex();
	}
	OutError.Reset();
	OnMonsterStateChanged.Broadcast(static_cast<int64>(Snapshot.entity_id.value));
	return true;
}

bool UMMOCombatStateSubsystem::ApplyDamageEvent(const mmo::DamageEvent& Event, FString& OutError)
{
	FMMOClientDamageEvent View;
	if (!AcceptEventSequence(Event.event_sequence, View.EventSequence, OutError)
		|| !ToCombatInt64(Event.result.cast_id.value, View.CastId)
		|| !ToCombatInt64(Event.result.skill_id.value, View.SkillId)
		|| !ToCombatEntityRef(Event.result.source, View.Source)
		|| !ToCombatEntityRef(Event.result.target, View.Target)
		|| !IsFiniteNonNegative(Event.result.attempted_amount)
		|| !IsFiniteNonNegative(Event.result.mitigated_amount)
		|| !IsFiniteNonNegative(Event.result.absorbed_amount)
		|| !IsFiniteNonNegative(Event.result.blocked_amount)
		|| !IsFiniteNonNegative(Event.result.effective_amount)
		|| !IsFiniteNonNegative(Event.result.target_health_after)
		|| static_cast<std::uint8_t>(Event.result.damage_type)
			> static_cast<std::uint8_t>(mmo::DamageType::TrueDamage)
		|| static_cast<std::uint8_t>(Event.result.hit_outcome)
			> static_cast<std::uint8_t>(mmo::HitOutcome::Evade))
	{
		if (OutError.IsEmpty()) OutError = TEXT("damage_event_invalid");
		return false;
	}
	LastEventSequence = View.EventSequence;
	View.DamageType = static_cast<EMMOClientDamageType>(Event.result.damage_type);
	View.HitOutcome = static_cast<EMMOClientHitOutcome>(Event.result.hit_outcome);
	View.AttemptedAmount = Event.result.attempted_amount;
	View.MitigatedAmount = Event.result.mitigated_amount;
	View.AbsorbedAmount = Event.result.absorbed_amount;
	View.BlockedAmount = Event.result.blocked_amount;
	View.EffectiveAmount = Event.result.effective_amount;
	View.TargetHealthAfter = Event.result.target_health_after;
	View.bLethal = Event.result.lethal;
	View.OccurredAtMs = Event.result.occurred_at_ms;

	FMMOClientCombatFeedEntry Feed;
	Feed.Kind = EMMOClientCombatEventKind::Damage;
	Feed.EventSequence = View.EventSequence;
	Feed.Source = View.Source;
	Feed.Target = View.Target;
	Feed.DefinitionId = View.SkillId;
	Feed.EffectiveAmount = View.EffectiveAmount;
	Feed.bCriticalOrLethal = View.bLethal || View.HitOutcome == EMMOClientHitOutcome::Critical;
	Feed.OccurredAtMs = View.OccurredAtMs;
	AddFeedEntry(Feed);
	UpdateMonsterHealth(View.Target.EntityId, View.TargetHealthAfter, View.bLethal, View.OccurredAtMs);
	OutError.Reset();
	return true;
}

bool UMMOCombatStateSubsystem::ApplyHealingEvent(const mmo::HealingEvent& Event, FString& OutError)
{
	FMMOClientHealingEvent View;
	if (!AcceptEventSequence(Event.event_sequence, View.EventSequence, OutError)
		|| !ToCombatInt64(Event.result.cast_id.value, View.CastId)
		|| !ToCombatInt64(Event.result.skill_id.value, View.SkillId)
		|| !ToCombatEntityRef(Event.result.source, View.Source)
		|| !ToCombatEntityRef(Event.result.target, View.Target)
		|| !IsFiniteNonNegative(Event.result.attempted_amount)
		|| !IsFiniteNonNegative(Event.result.effective_amount)
		|| !IsFiniteNonNegative(Event.result.overheal_amount)
		|| !IsFiniteNonNegative(Event.result.target_health_after))
	{
		if (OutError.IsEmpty()) OutError = TEXT("healing_event_invalid");
		return false;
	}
	LastEventSequence = View.EventSequence;
	View.AttemptedAmount = Event.result.attempted_amount;
	View.EffectiveAmount = Event.result.effective_amount;
	View.OverhealAmount = Event.result.overheal_amount;
	View.TargetHealthAfter = Event.result.target_health_after;
	View.bCritical = Event.result.critical;
	View.OccurredAtMs = Event.result.occurred_at_ms;

	FMMOClientCombatFeedEntry Feed;
	Feed.Kind = EMMOClientCombatEventKind::Healing;
	Feed.EventSequence = View.EventSequence;
	Feed.Source = View.Source;
	Feed.Target = View.Target;
	Feed.DefinitionId = View.SkillId;
	Feed.EffectiveAmount = View.EffectiveAmount;
	Feed.bCriticalOrLethal = View.bCritical;
	Feed.OccurredAtMs = View.OccurredAtMs;
	AddFeedEntry(Feed);
	UpdateMonsterHealth(View.Target.EntityId, View.TargetHealthAfter, false, View.OccurredAtMs);
	OutError.Reset();
	return true;
}

bool UMMOCombatStateSubsystem::ApplyStatusEffectApplied(
	const mmo::StatusEffectAppliedEvent& Event, FString& OutError)
{
	int64 Sequence = 0;
	FMMOClientStatusEffect View;
	if (!AcceptEventSequence(Event.event_sequence, Sequence, OutError)
		|| !Event.instance.instance_id.isValid() || !Event.instance.effect_id.isValid()
		|| !ToCombatInt64(Event.instance.instance_id.value, View.InstanceId)
		|| !ToCombatInt64(Event.instance.effect_id.value, View.EffectId)
		|| !ToCombatEntityRef(Event.instance.source, View.Source)
		|| !ToCombatEntityRef(Event.instance.target, View.Target)
		|| Event.instance.stack_count == 0
		|| static_cast<std::uint8_t>(Event.instance.lifecycle)
			> static_cast<std::uint8_t>(mmo::StatusEffectLifecycle::Removed))
	{
		if (OutError.IsEmpty()) OutError = TEXT("status_applied_event_invalid");
		return false;
	}
	LastEventSequence = Sequence;
	View.StackCount = Event.instance.stack_count;
	View.Lifecycle = static_cast<EMMOClientStatusEffectLifecycle>(Event.instance.lifecycle);
	View.AppliedAtMs = Event.instance.applied_at_ms;
	View.ExpiresAtMs = Event.instance.expires_at_ms;
	View.NextTickAtMs = Event.instance.next_tick_at_ms;
	if (const int32* Index = StatusIndexByInstanceId.Find(View.InstanceId))
		StatusEffects[*Index] = View;
	else
	{
		StatusEffects.Add(View);
		RebuildStatusIndex();
	}
	FMMOClientCombatFeedEntry Feed;
	Feed.Kind = EMMOClientCombatEventKind::StatusApplied;
	Feed.EventSequence = Sequence;
	Feed.Source = View.Source;
	Feed.Target = View.Target;
	Feed.DefinitionId = View.EffectId;
	Feed.OccurredAtMs = View.AppliedAtMs;
	AddFeedEntry(Feed);
	OnStatusEffectsChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOCombatStateSubsystem::ApplyStatusEffectRemoved(
	const mmo::StatusEffectRemovedEvent& Event, FString& OutError)
{
	int64 Sequence = 0;
	int64 InstanceId = 0;
	int64 EffectId = 0;
	FMMOClientEntityRef Target;
	if (!AcceptEventSequence(Event.event_sequence, Sequence, OutError)
		|| !Event.instance_id.isValid() || !Event.effect_id.isValid()
		|| !ToCombatInt64(Event.instance_id.value, InstanceId)
		|| !ToCombatInt64(Event.effect_id.value, EffectId)
		|| !ToCombatEntityRef(Event.target, Target))
	{
		if (OutError.IsEmpty()) OutError = TEXT("status_removed_event_invalid");
		return false;
	}
	LastEventSequence = Sequence;
	if (const int32* Index = StatusIndexByInstanceId.Find(InstanceId))
	{
		StatusEffects.RemoveAt(*Index);
		RebuildStatusIndex();
	}
	FMMOClientCombatFeedEntry Feed;
	Feed.Kind = EMMOClientCombatEventKind::StatusRemoved;
	Feed.EventSequence = Sequence;
	Feed.Target = Target;
	Feed.DefinitionId = EffectId;
	Feed.OccurredAtMs = Event.occurred_at_ms;
	AddFeedEntry(Feed);
	OnStatusEffectsChanged.Broadcast();
	OutError.Reset();
	return true;
}

bool UMMOCombatStateSubsystem::ApplyThreatTable(
	const mmo::ThreatTableState& Snapshot, FString& OutError)
{
	FMMOClientThreatTable View;
	if (!Snapshot.owner.id.isValid() || Snapshot.revision == 0
		|| !ToCombatEntityRef(Snapshot.owner, View.Owner)
		|| !ToCombatEntityRef(Snapshot.current_target, View.CurrentTarget)
		|| !ToCombatInt64(Snapshot.revision, View.Revision))
	{
		OutError = TEXT("threat_table_identity_invalid");
		return false;
	}
	for (const mmo::ThreatEntryState& Entry : Snapshot.entries)
	{
		FMMOClientThreatEntry ClientEntry;
		if (!Entry.source.id.isValid() || !ToCombatEntityRef(Entry.source, ClientEntry.Source)
			|| !IsFiniteNonNegative(Entry.threat))
		{
			OutError = TEXT("threat_entry_invalid");
			return false;
		}
		ClientEntry.Threat = Entry.threat;
		ClientEntry.UpdatedAtMs = Entry.updated_at_ms;
		View.Entries.Add(ClientEntry);
	}
	if (const int32* Index = ThreatIndexByOwnerId.Find(View.Owner.EntityId))
	{
		if (ThreatTables[*Index].Revision != 0 && View.Revision != 0
			&& View.Revision < ThreatTables[*Index].Revision)
		{
			OutError = TEXT("threat_table_revision_regressed");
			return false;
		}
		ThreatTables[*Index] = MoveTemp(View);
	}
	else
	{
		ThreatTables.Add(MoveTemp(View));
		RebuildThreatIndex();
	}
	OutError.Reset();
	OnThreatTableChanged.Broadcast(static_cast<int64>(Snapshot.owner.id.value));
	return true;
}

bool UMMOCombatStateSubsystem::ApplyThreatChanged(
	const mmo::ThreatChangedEvent& Event, FString& OutError)
{
	int64 Sequence = 0;
	FMMOClientEntityRef Owner;
	FMMOClientEntityRef Source;
	if (!AcceptEventSequence(Event.event_sequence, Sequence, OutError)
		|| !Event.owner.id.isValid() || !Event.source.id.isValid()
		|| !ToCombatEntityRef(Event.owner, Owner) || !ToCombatEntityRef(Event.source, Source)
		|| !std::isfinite(Event.delta) || !IsFiniteNonNegative(Event.total))
	{
		if (OutError.IsEmpty()) OutError = TEXT("threat_changed_event_invalid");
		return false;
	}
	LastEventSequence = Sequence;
	if (const int32* TableIndex = ThreatIndexByOwnerId.Find(Owner.EntityId))
	{
		FMMOClientThreatTable& Table = ThreatTables[*TableIndex];
		bool bFound = false;
		for (FMMOClientThreatEntry& Entry : Table.Entries)
		{
			if (Entry.Source.EntityId == Source.EntityId)
			{
				Entry.Threat = Event.total;
				Entry.UpdatedAtMs = Event.occurred_at_ms;
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			FMMOClientThreatEntry NewEntry;
			NewEntry.Source = Source;
			NewEntry.Threat = Event.total;
			NewEntry.UpdatedAtMs = Event.occurred_at_ms;
			Table.Entries.Add(NewEntry);
		}
	}
	FMMOClientCombatFeedEntry Feed;
	Feed.Kind = EMMOClientCombatEventKind::ThreatChanged;
	Feed.EventSequence = Sequence;
	Feed.Source = Source;
	Feed.Target = Owner;
	Feed.EffectiveAmount = Event.delta;
	Feed.OccurredAtMs = Event.occurred_at_ms;
	AddFeedEntry(Feed);
	OnThreatTableChanged.Broadcast(Owner.EntityId);
	OutError.Reset();
	return true;
}

bool UMMOCombatStateSubsystem::ApplySkillCastEvent(
	const mmo::SkillCastEvent& Event, FString& OutError)
{
	int64 Sequence = 0;
	FMMOClientSkillCastState View;
	if (!AcceptEventSequence(Event.event_sequence, Sequence, OutError)
		|| !BuildSkillCastView(Event.instance, View, OutError)
		|| static_cast<std::uint8_t>(Event.end_reason)
			> static_cast<std::uint8_t>(mmo::SkillCastFailureReason::ServerBusy)
		|| Event.occurred_at_ms < 0)
	{
		if (OutError.IsEmpty()) OutError = TEXT("skill_cast_event_invalid");
		return false;
	}
	View.EventSequence = Sequence;
	View.EndReason = static_cast<EMMOClientSkillCastFailureReason>(Event.end_reason);
	View.OccurredAtMs = Event.occurred_at_ms;

	if (const int32* Index = SkillCastIndexByCastId.Find(View.CastId))
	{
		SkillCasts[*Index] = View;
	}
	else
	{
		if (SkillCasts.Num() >= MaximumSkillCastEntries)
		{
			SkillCasts.RemoveAt(0, 1, EAllowShrinking::No);
		}
		SkillCasts.Add(View);
		RebuildSkillCastIndex();
	}
	LastEventSequence = Sequence;

	FMMOClientCombatFeedEntry Feed;
	Feed.Kind = EMMOClientCombatEventKind::SkillCast;
	Feed.EventSequence = Sequence;
	Feed.Source = View.Caster;
	Feed.Target = View.Target.Entity;
	Feed.DefinitionId = View.SkillId;
	Feed.OccurredAtMs = View.OccurredAtMs;
	AddFeedEntry(Feed);
	OnSkillCastsChanged.Broadcast(View.Caster.EntityId);
	OutError.Reset();
	return true;
}

void UMMOCombatStateSubsystem::ClearAuthoritativeCombatState()
{
	const bool bHadState = !CombatFeed.IsEmpty() || !Monsters.IsEmpty()
		|| !StatusEffects.IsEmpty() || !ThreatTables.IsEmpty() || !SkillCasts.IsEmpty();
	CombatFeed.Reset();
	Monsters.Reset();
	StatusEffects.Reset();
	ThreatTables.Reset();
	SkillCasts.Reset();
	LastEventSequence = 0;
	MonsterIndexByEntityId.Reset();
	StatusIndexByInstanceId.Reset();
	ThreatIndexByOwnerId.Reset();
	SkillCastIndexByCastId.Reset();
	if (bHadState)
	{
		OnCombatFeedChanged.Broadcast();
		OnMonsterStateChanged.Broadcast(0);
		OnStatusEffectsChanged.Broadcast();
		OnThreatTableChanged.Broadcast(0);
		OnSkillCastsChanged.Broadcast(0);
	}
}

bool UMMOCombatStateSubsystem::FindMonster(const int64 EntityId,
	FMMOClientMonsterInstance& OutMonster) const
{
	OutMonster = FMMOClientMonsterInstance{};
	const int32* Index = MonsterIndexByEntityId.Find(EntityId);
	if (!Index || !Monsters.IsValidIndex(*Index)) return false;
	OutMonster = Monsters[*Index];
	return true;
}

bool UMMOCombatStateSubsystem::FindStatusEffect(const int64 EffectInstanceId,
	FMMOClientStatusEffect& OutEffect) const
{
	OutEffect = FMMOClientStatusEffect{};
	const int32* Index = StatusIndexByInstanceId.Find(EffectInstanceId);
	if (!Index || !StatusEffects.IsValidIndex(*Index)) return false;
	OutEffect = StatusEffects[*Index];
	return true;
}

TArray<FMMOClientStatusEffect> UMMOCombatStateSubsystem::GetStatusEffectsForTarget(
	const int64 TargetEntityId) const
{
	TArray<FMMOClientStatusEffect> Result;
	for (const FMMOClientStatusEffect& Effect : StatusEffects)
	{
		if (Effect.Target.EntityId == TargetEntityId) Result.Add(Effect);
	}
	return Result;
}

bool UMMOCombatStateSubsystem::FindThreatTable(const int64 OwnerEntityId,
	FMMOClientThreatTable& OutTable) const
{
	OutTable = FMMOClientThreatTable{};
	const int32* Index = ThreatIndexByOwnerId.Find(OwnerEntityId);
	if (!Index || !ThreatTables.IsValidIndex(*Index)) return false;
	OutTable = ThreatTables[*Index];
	return true;
}

bool UMMOCombatStateSubsystem::FindSkillCast(
	const int64 CastId, FMMOClientSkillCastState& OutCast) const
{
	OutCast = FMMOClientSkillCastState{};
	const int32* Index = SkillCastIndexByCastId.Find(CastId);
	if (!Index || !SkillCasts.IsValidIndex(*Index)) return false;
	OutCast = SkillCasts[*Index];
	return true;
}

bool UMMOCombatStateSubsystem::FindLatestSkillCastForCaster(
	const int64 CasterEntityId, FMMOClientSkillCastState& OutCast) const
{
	OutCast = FMMOClientSkillCastState{};
	for (const FMMOClientSkillCastState& Cast : SkillCasts)
	{
		if (Cast.Caster.EntityId == CasterEntityId
			&& Cast.EventSequence > OutCast.EventSequence)
		{
			OutCast = Cast;
		}
	}
	return OutCast.CastId > 0;
}

bool UMMOCombatStateSubsystem::AcceptEventSequence(
	const std::uint64_t Sequence, int64& OutSequence, FString& OutError)
{
	if (Sequence == 0 || Sequence > static_cast<std::uint64_t>(MAX_int64))
	{
		OutError = TEXT("combat_event_sequence_invalid");
		return false;
	}
	OutSequence = static_cast<int64>(Sequence);
	if (LastEventSequence != 0 && OutSequence <= LastEventSequence)
	{
		OutError = TEXT("combat_event_sequence_not_increasing");
		return false;
	}
	return true;
}

void UMMOCombatStateSubsystem::AddFeedEntry(const FMMOClientCombatFeedEntry& Entry)
{
	CombatFeed.Add(Entry);
	const int32 Excess = CombatFeed.Num() - MaximumCombatFeedEntries;
	if (Excess > 0) CombatFeed.RemoveAt(0, Excess, EAllowShrinking::No);
	OnCombatFeedChanged.Broadcast();
}

void UMMOCombatStateSubsystem::UpdateMonsterHealth(
	const int64 EntityId, const double HealthAfter, const bool bLethal, const int64 OccurredAtMs)
{
	const int32* Index = MonsterIndexByEntityId.Find(EntityId);
	if (!Index || !Monsters.IsValidIndex(*Index)) return;
	FMMOClientMonsterInstance& Monster = Monsters[*Index];
	for (FMMOClientResourcePool& Resource : Monster.Resources)
	{
		if (Resource.Type == EMMOClientResourceType::Health)
		{
			Resource.Current = FMath::Clamp(HealthAfter, 0.0, Resource.Maximum);
			break;
		}
	}
	if (bLethal)
	{
		Monster.LifeState = EMMOClientMonsterLifeState::Dead;
		Monster.DiedAtMs = OccurredAtMs;
	}
	OnMonsterStateChanged.Broadcast(EntityId);
}

void UMMOCombatStateSubsystem::RebuildMonsterIndex()
{
	MonsterIndexByEntityId.Reset();
	for (int32 Index = 0; Index < Monsters.Num(); ++Index)
		MonsterIndexByEntityId.Add(Monsters[Index].EntityId, Index);
}

void UMMOCombatStateSubsystem::RebuildStatusIndex()
{
	StatusIndexByInstanceId.Reset();
	for (int32 Index = 0; Index < StatusEffects.Num(); ++Index)
		StatusIndexByInstanceId.Add(StatusEffects[Index].InstanceId, Index);
}

void UMMOCombatStateSubsystem::RebuildThreatIndex()
{
	ThreatIndexByOwnerId.Reset();
	for (int32 Index = 0; Index < ThreatTables.Num(); ++Index)
		ThreatIndexByOwnerId.Add(ThreatTables[Index].Owner.EntityId, Index);
}

void UMMOCombatStateSubsystem::RebuildSkillCastIndex()
{
	SkillCastIndexByCastId.Reset();
	for (int32 Index = 0; Index < SkillCasts.Num(); ++Index)
		SkillCastIndexByCastId.Add(SkillCasts[Index].CastId, Index);
}
