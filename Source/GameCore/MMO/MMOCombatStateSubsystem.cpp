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

	bool IsRuntimeSkillPhaseTerminal(const EMMOClientSkillCastPhase Phase)
	{
		return Phase == EMMOClientSkillCastPhase::Completed
			|| Phase == EMMOClientSkillCastPhase::Interrupted
			|| Phase == EMMOClientSkillCastPhase::Cancelled
			|| Phase == EMMOClientSkillCastPhase::Rejected;
	}

	bool IsRuntimeSkillPhaseTransitionValid(
		const EMMOClientSkillCastPhase Previous,
		const EMMOClientSkillCastPhase Next)
	{
		if (IsRuntimeSkillPhaseTerminal(Previous) || Next == EMMOClientSkillCastPhase::Rejected)
			return false;
		switch (Previous)
		{
		case EMMOClientSkillCastPhase::Requested:
			return Next == EMMOClientSkillCastPhase::Casting
				|| Next == EMMOClientSkillCastPhase::Channeling
				|| IsRuntimeSkillPhaseTerminal(Next);
		case EMMOClientSkillCastPhase::Casting:
			return Next == EMMOClientSkillCastPhase::Channeling
				|| Next == EMMOClientSkillCastPhase::Completed
				|| Next == EMMOClientSkillCastPhase::Interrupted
				|| Next == EMMOClientSkillCastPhase::Cancelled;
		case EMMOClientSkillCastPhase::Channeling:
			return Next == EMMOClientSkillCastPhase::Completed
				|| Next == EMMOClientSkillCastPhase::Interrupted
				|| Next == EMMOClientSkillCastPhase::Cancelled;
		default:
			return false;
		}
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
	RuntimeStatusLevelByInstanceId.Remove(View.InstanceId);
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
	RuntimeStatusLevelByInstanceId.Remove(InstanceId);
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

EMMORuntimeEventBatchApplyResult UMMOCombatStateSubsystem::ApplyRuntimeEventBatch(
	const mmo::skill_event_wire::RuntimeEventBatch& Batch, FString& OutError)
{
	using namespace mmo::skill_event_wire;
	if (LastRuntimeRevision != 0)
	{
		OutError = TEXT("runtime_event_schema_mixed");
		return EMMORuntimeEventBatchApplyResult::Invalid;
	}
	std::vector<std::uint8_t> Canonical;
	if (!EncodeRuntimeEventBatch(Batch, Canonical)
		|| Batch.latest_sequence > static_cast<std::uint64_t>(MAX_int64))
	{
		OutError = TEXT("runtime_event_batch_invalid");
		return EMMORuntimeEventBatchApplyResult::Invalid;
	}

	if (Batch.latest_sequence <= static_cast<std::uint64_t>(LastEventSequence))
	{
		OutError.Reset();
		return EMMORuntimeEventBatchApplyResult::IgnoredOld;
	}
	if (LastEventSequence == MAX_int64
		|| Batch.first_sequence != static_cast<std::uint64_t>(LastEventSequence + 1))
	{
		OutError = TEXT("runtime_event_sequence_gap");
		return EMMORuntimeEventBatchApplyResult::NeedsRecovery;
	}
	return ApplyRuntimeEventsStaged(Batch.events, Batch.latest_sequence,
		nullptr, nullptr, Batch.server_timestamp_ms, 0, OutError);
}

bool UMMOCombatStateSubsystem::EstablishRuntimeV2Baseline(
	const mmo::skill_event_wire::v2::RuntimeIdentity& Identity,
	const uint64 RuntimeRevision,
	FString& OutError)
{
	if (!Identity.isValid()
		|| Identity.character_id.value > static_cast<uint64>(MAX_int64)
		|| Identity.world_instance_id.value > static_cast<uint64>(MAX_int64))
	{
		OutError = TEXT("runtime_v2_baseline_identity_invalid");
		return false;
	}
	if (RuntimeRevision != 1)
	{
		OutError = TEXT("runtime_v2_baseline_revision_invalid");
		return false;
	}
	if (LastEventSequence != 0)
	{
		OutError = TEXT("runtime_v2_baseline_sequence_conflict");
		return false;
	}
	if (LastRuntimeRevision != 0
		&& (LastRuntimeRevision != RuntimeRevision
			|| RuntimeV2Identity.session_id != Identity.session_id
			|| RuntimeV2Identity.character_id != Identity.character_id
			|| RuntimeV2Identity.world_instance_id != Identity.world_instance_id))
	{
		OutError = TEXT("runtime_v2_baseline_revision_conflict");
		return false;
	}
	RuntimeV2Identity = Identity;
	LastRuntimeRevision = RuntimeRevision;
	OutError.Reset();
	return true;
}

EMMORuntimeEventBatchApplyResult
UMMOCombatStateSubsystem::ApplyRuntimeEventTransactionV2(
	const mmo::skill_event_wire::v2::RuntimeEventTransaction& Transaction,
	const FMMOClientSkillBook& ActiveSkillBook,
	FString& OutError)
{
	using namespace mmo::skill_event_wire;
	using namespace mmo::skill_event_wire::v2;
	if (!Transaction.identity.isValid()
		|| Transaction.base_runtime_revision == 0
		|| Transaction.base_runtime_revision == MAX_uint64
		|| Transaction.runtime_revision != Transaction.base_runtime_revision + 1
		|| Transaction.first_sequence == 0
		|| Transaction.latest_sequence > static_cast<uint64>(MAX_int64)
		|| Transaction.server_timestamp_ms <= 0
		|| Transaction.events.empty()
		|| Transaction.events.size() > MaximumTransactionEvents
		|| Transaction.first_sequence > MAX_uint64 - (Transaction.events.size() - 1)
		|| Transaction.latest_sequence
			!= Transaction.first_sequence + Transaction.events.size() - 1)
	{
		OutError = TEXT("runtime_v2_transaction_invalid");
		return EMMORuntimeEventBatchApplyResult::Invalid;
	}
	if (!RuntimeV2Identity.isValid()
		|| Transaction.identity.session_id != RuntimeV2Identity.session_id
		|| Transaction.identity.character_id != RuntimeV2Identity.character_id
		|| Transaction.identity.world_instance_id
			!= RuntimeV2Identity.world_instance_id)
	{
		OutError = TEXT("runtime_v2_identity_mismatch");
		return EMMORuntimeEventBatchApplyResult::NeedsRecovery;
	}

	int64 TransactionCharacterId = 0;
	if (!ToCombatInt64(Transaction.identity.character_id.value,
			TransactionCharacterId)
		|| ActiveSkillBook.CharacterId <= 0
		|| ActiveSkillBook.CasterEntityId <= 0
		|| ActiveSkillBook.Revision <= 0
		|| TransactionCharacterId != ActiveSkillBook.CharacterId)
	{
		OutError = TEXT("runtime_v2_active_skill_book_identity_mismatch");
		return EMMORuntimeEventBatchApplyResult::Invalid;
	}

	mmo::TimestampMs PreviousOccurredAtMs = 0;
	for (std::size_t Index = 0; Index < Transaction.events.size(); ++Index)
	{
		const mmo::skill_event_wire::v2::RuntimeEvent& Event =
			Transaction.events[Index];
		if (!mmo::skill_event_wire::v2::IsValidRuntimeEvent(Event)
			|| Event.base.sequence != Transaction.first_sequence + Index
			|| Event.base.occurred_at_ms > Transaction.server_timestamp_ms
			|| (Index != 0 && PreviousOccurredAtMs > Event.base.occurred_at_ms))
		{
			OutError = TEXT("runtime_v2_transaction_event_invalid");
			return EMMORuntimeEventBatchApplyResult::Invalid;
		}
		PreviousOccurredAtMs = Event.base.occurred_at_ms;
	}

	if (Transaction.runtime_revision <= LastRuntimeRevision
		&& Transaction.latest_sequence <= static_cast<uint64>(LastEventSequence))
	{
		OutError.Reset();
		return EMMORuntimeEventBatchApplyResult::IgnoredOld;
	}
	if (LastRuntimeRevision == 0
		|| LastRuntimeRevision == MAX_uint64
		|| Transaction.base_runtime_revision != LastRuntimeRevision
		|| Transaction.runtime_revision != LastRuntimeRevision + 1)
	{
		OutError = TEXT("runtime_v2_revision_gap");
		return EMMORuntimeEventBatchApplyResult::NeedsRecovery;
	}
	if (LastEventSequence == MAX_int64
		|| Transaction.first_sequence != static_cast<uint64>(LastEventSequence + 1))
	{
		OutError = TEXT("runtime_event_sequence_gap");
		return EMMORuntimeEventBatchApplyResult::NeedsRecovery;
	}

	std::vector<mmo::skill_event_wire::RuntimeEvent> BaseEvents;
	BaseEvents.reserve(Transaction.events.size());
	for (const mmo::skill_event_wire::v2::RuntimeEvent& Event : Transaction.events)
		BaseEvents.push_back(Event.base);
	return ApplyRuntimeEventsStaged(BaseEvents, Transaction.latest_sequence,
		&Transaction.events, &ActiveSkillBook, Transaction.server_timestamp_ms,
		Transaction.runtime_revision, OutError);
}

EMMORuntimeEventBatchApplyResult UMMOCombatStateSubsystem::ApplyRuntimeEventsStaged(
	const std::vector<mmo::skill_event_wire::RuntimeEvent>& Events,
	const uint64 LatestSequence,
	const std::vector<mmo::skill_event_wire::v2::RuntimeEvent>* V2Events,
	const FMMOClientSkillBook* ActiveSkillBook,
	const int64 ServerTimestampMs,
	const uint64 RuntimeRevision,
	FString& OutError)
{
	using namespace mmo::skill_event_wire;

	TArray<FMMOClientCombatFeedEntry> StagedFeed = CombatFeed;
	TArray<FMMOClientMonsterInstance> StagedMonsters = Monsters;
	TArray<FMMOClientStatusEffect> StagedStatuses = StatusEffects;
	TArray<FMMOClientSkillCastState> StagedCasts = SkillCasts;
	TArray<FMMOClientRuntimeResourceState> StagedResources = RuntimeResources;
	TArray<FMMOClientRuntimeTeleportView> StagedTeleports = RuntimeTeleports;
	TArray<FMMOClientRuntimeSkillCooldownState> StagedCooldowns = RuntimeSkillCooldowns;
	TMap<int64, int32> StagedMonsterIndex = MonsterIndexByEntityId;
	TMap<int64, int32> StagedStatusIndex = StatusIndexByInstanceId;
	TMap<int64, int32> StagedCastIndex = SkillCastIndexByCastId;
	TMap<int64, int32> StagedStatusLevels = RuntimeStatusLevelByInstanceId;
	TArray<int64> ChangedMonsterIds;
	TArray<int64> ChangedCastCasterIds;
	TArray<TPair<int64, EMMOClientResourceType>> ChangedResources;
	TArray<int64> ChangedTeleportIds;
	TArray<int64> ChangedCooldownSkillIds;
	bool bFeedChanged = false;
	bool bStatusesChanged = false;

	const auto AppendFeed = [this, &StagedFeed, &bFeedChanged](
		const FMMOClientCombatFeedEntry& Entry)
	{
		StagedFeed.Add(Entry);
		const int32 Excess = StagedFeed.Num() - MaximumCombatFeedEntries;
		if (Excess > 0) StagedFeed.RemoveAt(0, Excess, EAllowShrinking::No);
		bFeedChanged = true;
	};
	const auto StageRuntimeResource = [this, &StagedResources, &ChangedResources](
		const FMMOClientRuntimeResourceState& View)
	{
		const int32 ExistingIndex = StagedResources.IndexOfByPredicate(
			[&View](const FMMOClientRuntimeResourceState& Existing)
			{
				return Existing.Target.EntityId == View.Target.EntityId
					&& Existing.ResourceType == View.ResourceType;
			});
		if (StagedResources.IsValidIndex(ExistingIndex))
		{
			StagedResources[ExistingIndex] = View;
		}
		else
		{
			if (StagedResources.Num() >= MaximumRuntimeProjectionEntries)
				StagedResources.RemoveAt(0, 1, EAllowShrinking::No);
			StagedResources.Add(View);
		}
		if (!ChangedResources.ContainsByPredicate(
			[&View](const TPair<int64, EMMOClientResourceType>& Change)
			{
				return Change.Key == View.Target.EntityId
					&& Change.Value == View.ResourceType;
			}))
		{
			ChangedResources.Add(TPair<int64, EMMOClientResourceType>(
				View.Target.EntityId, View.ResourceType));
		}
	};
	const auto RebuildStagedStatusIndex = [&StagedStatuses, &StagedStatusIndex]()
	{
		StagedStatusIndex.Reset();
		for (int32 Index = 0; Index < StagedStatuses.Num(); ++Index)
			StagedStatusIndex.Add(StagedStatuses[Index].InstanceId, Index);
	};
	const auto RebuildStagedCastIndex = [&StagedCasts, &StagedCastIndex]()
	{
		StagedCastIndex.Reset();
		for (int32 Index = 0; Index < StagedCasts.Num(); ++Index)
		{
			if (StagedCasts[Index].CastId > 0)
				StagedCastIndex.Add(StagedCasts[Index].CastId, Index);
		}
	};

	for (std::size_t EventIndex = 0; EventIndex < Events.size(); ++EventIndex)
	{
		const RuntimeEvent& Event = Events[EventIndex];
		int64 Sequence = 0;
		int64 CastId = 0;
		int64 RequestId = 0;
		int64 StatusInstanceId = 0;
		FMMOClientEntityRef Source;
		FMMOClientEntityRef Target;
		if (!ToCombatInt64(Event.sequence, Sequence)
			|| !ToCombatInt64(Event.cast_id.value, CastId)
			|| !ToCombatInt64(Event.request_id.value, RequestId)
			|| !ToCombatInt64(Event.status_instance_id.value, StatusInstanceId)
			|| !ToCombatEntityRef(
				mmo::EntityRef{Event.source_entity_id, Event.source_entity_kind}, Source)
			|| !ToCombatEntityRef(
				mmo::EntityRef{Event.target_entity_id, Event.target_entity_kind}, Target))
		{
			OutError = TEXT("runtime_event_client_range_invalid");
			return EMMORuntimeEventBatchApplyResult::Invalid;
		}

		switch (Event.type)
		{
		case RuntimeEventType::Cast:
		{
			FMMOClientTargetSpec CastTarget;
			if (!ToTargetSpec(Event.target, CastTarget))
			{
				OutError = TEXT("runtime_cast_target_invalid");
				return EMMORuntimeEventBatchApplyResult::Invalid;
			}
			FMMOClientSkillCastState View;
			View.EventSequence = Sequence;
			View.CastId = CastId;
			View.RequestId = RequestId;
			View.Caster = Source;
			View.SkillId = static_cast<int64>(Event.skill_id.value);
			View.SkillLevel = static_cast<int32>(Event.skill_level);
			View.Target = CastTarget;
			View.Phase = static_cast<EMMOClientSkillCastPhase>(Event.cast_phase);
			View.EndReason = static_cast<EMMOClientSkillCastFailureReason>(Event.failure_reason);
			View.OccurredAtMs = Event.occurred_at_ms;

			int32 ExistingIndex = INDEX_NONE;
			if (View.CastId > 0)
			{
				if (const int32* Found = StagedCastIndex.Find(View.CastId))
					ExistingIndex = *Found;
				if (ExistingIndex == INDEX_NONE)
				{
					const int32 RequestIndex = StagedCasts.IndexOfByPredicate(
						[&View](const FMMOClientSkillCastState& Existing)
						{
							return Existing.RequestId == View.RequestId;
						});
					if (RequestIndex != INDEX_NONE)
					{
						OutError = TEXT("runtime_cast_id_changed");
						return EMMORuntimeEventBatchApplyResult::Invalid;
					}
				}
			}
			else
			{
				ExistingIndex = StagedCasts.IndexOfByPredicate(
					[&View](const FMMOClientSkillCastState& Existing)
					{
						return Existing.RequestId == View.RequestId;
					});
			}
			if (StagedCasts.IsValidIndex(ExistingIndex))
			{
				const FMMOClientSkillCastState& Existing = StagedCasts[ExistingIndex];
				if (!IsRuntimeSkillPhaseTransitionValid(Existing.Phase, View.Phase))
				{
					OutError = TEXT("runtime_cast_phase_regressed");
					return EMMORuntimeEventBatchApplyResult::Invalid;
				}
				View.StartedAtMs = Existing.StartedAtMs;
			}
			if (View.Phase == EMMOClientSkillCastPhase::Requested
				|| View.Phase == EMMOClientSkillCastPhase::Casting
				|| View.Phase == EMMOClientSkillCastPhase::Channeling)
			{
				if (View.StartedAtMs == 0) View.StartedAtMs = View.OccurredAtMs;
			}
			else if (View.Phase != EMMOClientSkillCastPhase::Rejected)
			{
				View.CompletesAtMs = View.OccurredAtMs;
			}
			if (StagedCasts.IsValidIndex(ExistingIndex))
				StagedCasts[ExistingIndex] = View;
			else
			{
				if (StagedCasts.Num() >= MaximumSkillCastEntries)
					StagedCasts.RemoveAt(0, 1, EAllowShrinking::No);
				StagedCasts.Add(View);
				RebuildStagedCastIndex();
			}
			FMMOClientCombatFeedEntry Feed;
			Feed.Kind = EMMOClientCombatEventKind::SkillCast;
			Feed.EventSequence = Sequence;
			Feed.Source = Source;
			Feed.Target = CastTarget.Entity;
			Feed.DefinitionId = View.SkillId;
			Feed.OccurredAtMs = View.OccurredAtMs;
			AppendFeed(Feed);
			ChangedCastCasterIds.AddUnique(Source.EntityId);
			break;
		}

		case RuntimeEventType::Damage:
		case RuntimeEventType::Healing:
		{
			FMMOClientCombatFeedEntry Feed;
			Feed.Kind = Event.type == RuntimeEventType::Damage
				? EMMOClientCombatEventKind::Damage : EMMOClientCombatEventKind::Healing;
			Feed.EventSequence = Sequence;
			Feed.Source = Source;
			Feed.Target = Target;
			Feed.DefinitionId = static_cast<int64>(Event.skill_id.value);
			Feed.EffectiveAmount = Event.effective_amount;
			Feed.bCriticalOrLethal = Event.flag
				|| (Event.type == RuntimeEventType::Damage
					&& Event.hit_outcome == HitOutcome::Critical);
			Feed.OccurredAtMs = Event.occurred_at_ms;
			AppendFeed(Feed);
			FMMOClientRuntimeResourceState Health;
			Health.EventSequence = Sequence;
			Health.CastId = CastId;
			Health.SkillId = static_cast<int64>(Event.skill_id.value);
			Health.SkillLevel = static_cast<int32>(Event.skill_level);
			Health.Source = Source;
			Health.Target = Target;
			Health.ResourceType = EMMOClientResourceType::Health;
			Health.Delta = Event.type == RuntimeEventType::Damage
				? -Event.effective_amount : Event.effective_amount;
			Health.ValueAfter = Event.value_after;
			Health.OccurredAtMs = Event.occurred_at_ms;
			StageRuntimeResource(Health);
			if (const int32* MonsterIndex = StagedMonsterIndex.Find(Target.EntityId))
			{
				if (StagedMonsters.IsValidIndex(*MonsterIndex))
				{
					FMMOClientMonsterInstance& Monster = StagedMonsters[*MonsterIndex];
					for (FMMOClientResourcePool& Resource : Monster.Resources)
					{
						if (Resource.Type == EMMOClientResourceType::Health)
						{
							Resource.Current = FMath::Clamp(
								Event.value_after, 0.0, Resource.Maximum);
							break;
						}
					}
					if (Event.type == RuntimeEventType::Damage && Event.flag)
					{
						Monster.LifeState = EMMOClientMonsterLifeState::Dead;
						Monster.DiedAtMs = Event.occurred_at_ms;
					}
					ChangedMonsterIds.AddUnique(Target.EntityId);
				}
			}
			break;
		}

		case RuntimeEventType::ResourceChanged:
		{
			FMMOClientRuntimeResourceState View;
			View.EventSequence = Sequence;
			View.CastId = CastId;
			View.SkillId = static_cast<int64>(Event.skill_id.value);
			View.SkillLevel = static_cast<int32>(Event.skill_level);
			View.Source = Source;
			View.Target = Target;
			View.ResourceType = static_cast<EMMOClientResourceType>(Event.resource_type);
			View.Delta = Event.effective_amount;
			View.ValueAfter = Event.value_after;
			View.OccurredAtMs = Event.occurred_at_ms;
			StageRuntimeResource(View);
			if (const int32* MonsterIndex = StagedMonsterIndex.Find(Target.EntityId))
			{
				if (StagedMonsters.IsValidIndex(*MonsterIndex))
				{
					for (FMMOClientResourcePool& Resource :
						StagedMonsters[*MonsterIndex].Resources)
					{
						if (Resource.Type == View.ResourceType)
						{
							Resource.Current = FMath::Clamp(
								View.ValueAfter, 0.0, Resource.Maximum);
							ChangedMonsterIds.AddUnique(Target.EntityId);
							break;
						}
					}
				}
			}
			break;
		}

		case RuntimeEventType::StatusApplied:
		{
			FMMOClientStatusEffect View;
			View.InstanceId = StatusInstanceId;
			View.EffectId = static_cast<int64>(Event.status_effect_id.value);
			View.Source = Source;
			View.Target = Target;
			View.StackCount = static_cast<int32>(Event.status_stack_count);
			View.Lifecycle = EMMOClientStatusEffectLifecycle::Active;
			View.AppliedAtMs = Event.occurred_at_ms;
			View.ExpiresAtMs = Event.status_expires_at_ms;
			View.NextTickAtMs = Event.status_next_tick_at_ms;
			if (const int32* ExistingIndex = StagedStatusIndex.Find(View.InstanceId))
				StagedStatuses[*ExistingIndex] = View;
			else
			{
				if (StagedStatuses.Num()
					>= static_cast<int32>(MaximumSnapshotStatuses))
				{
					OutError = TEXT("runtime_status_capacity_exceeded");
					return EMMORuntimeEventBatchApplyResult::Invalid;
				}
				StagedStatuses.Add(View);
				RebuildStagedStatusIndex();
			}
			StagedStatusLevels.Add(View.InstanceId, static_cast<int32>(Event.status_level));
			FMMOClientCombatFeedEntry Feed;
			Feed.Kind = EMMOClientCombatEventKind::StatusApplied;
			Feed.EventSequence = Sequence;
			Feed.Source = Source;
			Feed.Target = Target;
			Feed.DefinitionId = View.EffectId;
			Feed.OccurredAtMs = View.AppliedAtMs;
			AppendFeed(Feed);
			bStatusesChanged = true;
			break;
		}

		case RuntimeEventType::StatusRemoved:
		{
			if (const int32* ExistingIndex = StagedStatusIndex.Find(StatusInstanceId))
			{
				StagedStatuses.RemoveAt(*ExistingIndex);
				RebuildStagedStatusIndex();
			}
			StagedStatusLevels.Remove(StatusInstanceId);
			FMMOClientCombatFeedEntry Feed;
			Feed.Kind = EMMOClientCombatEventKind::StatusRemoved;
			Feed.EventSequence = Sequence;
			Feed.Target = Target;
			Feed.DefinitionId = static_cast<int64>(Event.status_effect_id.value);
			Feed.OccurredAtMs = Event.occurred_at_ms;
			AppendFeed(Feed);
			bStatusesChanged = true;
			break;
		}

		case RuntimeEventType::Teleport:
		{
			FMMOClientTargetSpec TeleportTarget;
			if (!ToTargetSpec(Event.target, TeleportTarget))
			{
				OutError = TEXT("runtime_teleport_target_invalid");
				return EMMORuntimeEventBatchApplyResult::Invalid;
			}
			FMMOClientRuntimeTeleportView View;
			View.EventSequence = Sequence;
			View.CastId = CastId;
			View.SkillId = static_cast<int64>(Event.skill_id.value);
			View.SkillLevel = static_cast<int32>(Event.skill_level);
			View.Entity = Source;
			View.Destination = TeleportTarget.Location;
			View.OccurredAtMs = Event.occurred_at_ms;
			const int32 ExistingIndex = StagedTeleports.IndexOfByPredicate(
				[&View](const FMMOClientRuntimeTeleportView& Existing)
				{
					return Existing.Entity.EntityId == View.Entity.EntityId;
				});
			if (StagedTeleports.IsValidIndex(ExistingIndex))
				StagedTeleports[ExistingIndex] = View;
			else
			{
				if (StagedTeleports.Num() >= MaximumRuntimeProjectionEntries)
					StagedTeleports.RemoveAt(0, 1, EAllowShrinking::No);
				StagedTeleports.Add(View);
			}
			ChangedTeleportIds.AddUnique(Source.EntityId);
			break;
		}

		case RuntimeEventType::CooldownChanged:
		{
			if (V2Events == nullptr || ActiveSkillBook == nullptr
				|| V2Events->size() != Events.size())
			{
				OutError = TEXT("runtime_event_schema_v2_required");
				return EMMORuntimeEventBatchApplyResult::Invalid;
			}
			const mmo::skill_event_wire::v2::RuntimeEvent& V2Event =
				(*V2Events)[EventIndex];
			if (Source.Kind != EMMOClientEntityKind::Player
				|| Source.EntityId != ActiveSkillBook->CasterEntityId)
			{
				OutError = TEXT("runtime_cooldown_caster_mismatch");
				return EMMORuntimeEventBatchApplyResult::Invalid;
			}
			if (Event.skill_level > static_cast<std::uint32_t>(MAX_int32))
			{
				OutError = TEXT("runtime_cooldown_skill_level_out_of_range");
				return EMMORuntimeEventBatchApplyResult::Invalid;
			}
			const FMMOClientLearnedSkill* LearnedSkill =
				ActiveSkillBook->LearnedSkills.FindByPredicate(
					[&Event](const FMMOClientLearnedSkill& Skill)
					{
						return Skill.SkillId == static_cast<int64>(Event.skill_id.value);
					});
			if (LearnedSkill == nullptr)
			{
				OutError = TEXT("runtime_cooldown_unlearned_skill");
				return EMMORuntimeEventBatchApplyResult::Invalid;
			}
			if (LearnedSkill->Level != static_cast<int32>(Event.skill_level))
			{
				OutError = TEXT("runtime_cooldown_skill_level_mismatch");
				return EMMORuntimeEventBatchApplyResult::Invalid;
			}

			FMMOClientRuntimeSkillCooldownState View;
			View.EventSequence = Sequence;
			View.CastId = CastId;
			View.SkillId = static_cast<int64>(Event.skill_id.value);
			View.SkillLevel = static_cast<int32>(Event.skill_level);
			View.Source = Source;
			View.CooldownGroupId = static_cast<int64>(V2Event.cooldown_group_id.value);
			View.AvailableCharges = static_cast<int32>(V2Event.available_charges);
			View.MaximumCharges = static_cast<int32>(V2Event.maximum_charges);
			View.ReadyAtMs = V2Event.skill_ready_at_ms;
			View.NextChargeAtMs = V2Event.next_charge_at_ms;
			View.GlobalReadyAtMs = V2Event.global_ready_at_ms;
			View.OccurredAtMs = Event.occurred_at_ms;
			View.ServerTimestampMs = ServerTimestampMs;
			const int32 ExistingIndex = StagedCooldowns.IndexOfByPredicate(
				[&View](const FMMOClientRuntimeSkillCooldownState& Existing)
				{
					return Existing.SkillId == View.SkillId;
				});
			if (StagedCooldowns.IsValidIndex(ExistingIndex))
			{
				StagedCooldowns[ExistingIndex] = View;
			}
			else
			{
				if (StagedCooldowns.Num() >= MaximumRuntimeProjectionEntries)
					StagedCooldowns.RemoveAt(0, 1, EAllowShrinking::No);
				StagedCooldowns.Add(View);
			}
			ChangedCooldownSkillIds.AddUnique(View.SkillId);
			break;
		}
		}
	}

	CombatFeed = MoveTemp(StagedFeed);
	Monsters = MoveTemp(StagedMonsters);
	StatusEffects = MoveTemp(StagedStatuses);
	SkillCasts = MoveTemp(StagedCasts);
	RuntimeResources = MoveTemp(StagedResources);
	RuntimeTeleports = MoveTemp(StagedTeleports);
	RuntimeSkillCooldowns = MoveTemp(StagedCooldowns);
	MonsterIndexByEntityId = MoveTemp(StagedMonsterIndex);
	StatusIndexByInstanceId = MoveTemp(StagedStatusIndex);
	SkillCastIndexByCastId = MoveTemp(StagedCastIndex);
	RuntimeStatusLevelByInstanceId = MoveTemp(StagedStatusLevels);
	LastEventSequence = static_cast<int64>(LatestSequence);
	if (RuntimeRevision != 0) LastRuntimeRevision = RuntimeRevision;
	OutError.Reset();

	if (bFeedChanged) OnCombatFeedChanged.Broadcast();
	for (const int64 EntityId : ChangedMonsterIds) OnMonsterStateChanged.Broadcast(EntityId);
	if (bStatusesChanged) OnStatusEffectsChanged.Broadcast();
	for (const int64 EntityId : ChangedCastCasterIds) OnSkillCastsChanged.Broadcast(EntityId);
	for (const TPair<int64, EMMOClientResourceType>& Change : ChangedResources)
		OnRuntimeResourceChanged.Broadcast(Change.Key, Change.Value);
	for (const int64 EntityId : ChangedTeleportIds)
		OnRuntimeTeleportObserved.Broadcast(EntityId);
	for (const int64 SkillId : ChangedCooldownSkillIds)
		OnRuntimeSkillCooldownChanged.Broadcast(SkillId);
	return EMMORuntimeEventBatchApplyResult::Applied;
}

bool UMMOCombatStateSubsystem::BeginRuntimeRecovery(
	const mmo::RequestId RequestId, const double DeadlineSeconds, FString& OutError)
{
	if (!RequestId.isValid() || !std::isfinite(DeadlineSeconds) || DeadlineSeconds <= 0.0)
	{
		OutError = TEXT("runtime_recovery_request_invalid");
		return false;
	}
	if (HasPendingRuntimeRecovery())
	{
		OutError = TEXT("runtime_recovery_already_pending");
		return false;
	}
	PendingRecoveryRequestId = RequestId.value;
	PendingRecoveryLastSequence = LastEventSequence;
	PendingRecoveryDeadlineSeconds = DeadlineSeconds;
	OutError.Reset();
	return true;
}

bool UMMOCombatStateSubsystem::ExpireRuntimeRecovery(const double CurrentTimeSeconds)
{
	if (!HasPendingRuntimeRecovery() || !std::isfinite(CurrentTimeSeconds)
		|| CurrentTimeSeconds < PendingRecoveryDeadlineSeconds)
	{
		return false;
	}
	CancelRuntimeRecovery();
	return true;
}

void UMMOCombatStateSubsystem::CancelRuntimeRecovery()
{
	PendingRecoveryRequestId = 0;
	PendingRecoveryLastSequence = 0;
	PendingRecoveryDeadlineSeconds = 0.0;
}

bool UMMOCombatStateSubsystem::ApplyRuntimeRecoverySnapshot(
	const mmo::skill_event_wire::RecoverySnapshot& Snapshot,
	FMMOClientRuntimeRecoveryApplied& OutApplied,
	FString& OutError)
{
	using namespace mmo::skill_event_wire;
	OutApplied = FMMOClientRuntimeRecoveryApplied{};
	if (!HasPendingRuntimeRecovery()
		|| Snapshot.request_id.value != PendingRecoveryRequestId)
	{
		OutError = TEXT("runtime_recovery_response_unsolicited");
		return false;
	}
	if (LastRuntimeRevision != 0 || RuntimeV2Identity.isValid())
	{
		CancelRuntimeRecovery();
		OutError = TEXT("runtime_recovery_schema_mixed");
		return false;
	}

	std::vector<std::uint8_t> Canonical;
	if (!EncodeRecoverySnapshot(Snapshot, Canonical))
	{
		CancelRuntimeRecovery();
		OutError = TEXT("runtime_recovery_snapshot_invalid");
		return false;
	}
	if (!Snapshot.succeeded())
	{
		CancelRuntimeRecovery();
		OutError = FString::Printf(TEXT("runtime_recovery_rejected_%u"),
			static_cast<uint32>(Snapshot.code));
		return false;
	}
	if (Snapshot.latest_sequence > static_cast<std::uint64_t>(MAX_int64)
		|| Snapshot.latest_sequence
			< static_cast<std::uint64_t>(PendingRecoveryLastSequence)
		|| Snapshot.latest_sequence < static_cast<std::uint64_t>(LastEventSequence))
	{
		CancelRuntimeRecovery();
		OutError = TEXT("runtime_recovery_sequence_regressed");
		return false;
	}
	if (Snapshot.latest_sequence != 0)
	{
		// Schema v1 only carries active statuses and local skill energy. Advancing
		// a non-empty stream here would permanently skip resource, cast, damage,
		// healing, teleport, and monster projections that are not in the snapshot.
		CancelRuntimeRecovery();
		OutError = TEXT("runtime_recovery_v1_snapshot_incomplete");
		return false;
	}

	TArray<FMMOClientStatusEffect> ReplacementStatuses;
	TMap<int64, int32> ReplacementStatusIndex;
	TMap<int64, int32> ReplacementStatusLevels;
	ReplacementStatuses.Reserve(static_cast<int32>(Snapshot.statuses.size()));
	for (const StatusSnapshotEntry& Status : Snapshot.statuses)
	{
		FMMOClientStatusEffect View;
		if (!ToCombatInt64(Status.status_instance_id.value, View.InstanceId)
			|| !ToCombatEntityRef(
				mmo::EntityRef{Status.source_entity_id, Status.source_entity_kind}, View.Source)
			|| !ToCombatEntityRef(
				mmo::EntityRef{Status.target_entity_id, Status.target_entity_kind}, View.Target))
		{
			CancelRuntimeRecovery();
			OutError = TEXT("runtime_recovery_status_client_range_invalid");
			return false;
		}
		View.EffectId = static_cast<int64>(Status.status_effect_id.value);
		View.StackCount = static_cast<int32>(Status.stack_count);
		View.Lifecycle = EMMOClientStatusEffectLifecycle::Active;
		View.AppliedAtMs = Status.applied_at_ms;
		View.ExpiresAtMs = Status.expires_at_ms;
		View.NextTickAtMs = Status.next_tick_at_ms;
		ReplacementStatusIndex.Add(View.InstanceId, ReplacementStatuses.Num());
		ReplacementStatusLevels.Add(
			View.InstanceId, static_cast<int32>(Status.status_level));
		ReplacementStatuses.Add(MoveTemp(View));
	}

	StatusEffects = MoveTemp(ReplacementStatuses);
	StatusIndexByInstanceId = MoveTemp(ReplacementStatusIndex);
	RuntimeStatusLevelByInstanceId = MoveTemp(ReplacementStatusLevels);
	LastEventSequence = static_cast<int64>(Snapshot.latest_sequence);
	OutApplied.LastEventSequence = LastEventSequence;
	OutApplied.ServerTimestampMs = Snapshot.server_timestamp_ms;
	OutApplied.RemainingSkillEnergy = Snapshot.remaining_skill_energy;
	CancelRuntimeRecovery();
	OutError.Reset();
	OnStatusEffectsChanged.Broadcast();
	return true;
}

void UMMOCombatStateSubsystem::ClearAuthoritativeCombatState()
{
	const bool bHadState = !CombatFeed.IsEmpty() || !Monsters.IsEmpty()
		|| !StatusEffects.IsEmpty() || !ThreatTables.IsEmpty() || !SkillCasts.IsEmpty()
		|| !RuntimeResources.IsEmpty() || !RuntimeTeleports.IsEmpty()
		|| !RuntimeSkillCooldowns.IsEmpty() || LastRuntimeRevision != 0;
	const bool bHadRuntimeCooldowns = !RuntimeSkillCooldowns.IsEmpty();
	CombatFeed.Reset();
	Monsters.Reset();
	StatusEffects.Reset();
	ThreatTables.Reset();
	SkillCasts.Reset();
	RuntimeResources.Reset();
	RuntimeTeleports.Reset();
	RuntimeSkillCooldowns.Reset();
	LastEventSequence = 0;
	LastRuntimeRevision = 0;
	RuntimeV2Identity = {};
	MonsterIndexByEntityId.Reset();
	StatusIndexByInstanceId.Reset();
	ThreatIndexByOwnerId.Reset();
	SkillCastIndexByCastId.Reset();
	RuntimeStatusLevelByInstanceId.Reset();
	CancelRuntimeRecovery();
	if (bHadState)
	{
		OnCombatFeedChanged.Broadcast();
		OnMonsterStateChanged.Broadcast(0);
		OnStatusEffectsChanged.Broadcast();
		OnThreatTableChanged.Broadcast(0);
		OnSkillCastsChanged.Broadcast(0);
		OnRuntimeResourceChanged.Broadcast(0, EMMOClientResourceType::Custom);
		OnRuntimeTeleportObserved.Broadcast(0);
		if (bHadRuntimeCooldowns) OnRuntimeSkillCooldownChanged.Broadcast(0);
	}
	// Resource consumers may hold an authoritative snapshot that was populated
	// outside the runtime-event arrays. Use an explicit lifecycle notification
	// instead of overloading the invalid (0, Custom) resource sentinel.
	OnCombatStateCleared.Broadcast();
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

bool UMMOCombatStateSubsystem::FindRuntimeResourceState(
	const int64 EntityId,
	const EMMOClientResourceType ResourceType,
	FMMOClientRuntimeResourceState& OutState) const
{
	OutState = FMMOClientRuntimeResourceState{};
	const FMMOClientRuntimeResourceState* Found = RuntimeResources.FindByPredicate(
		[EntityId, ResourceType](const FMMOClientRuntimeResourceState& State)
		{
			return State.Target.EntityId == EntityId && State.ResourceType == ResourceType;
		});
	if (!Found) return false;
	OutState = *Found;
	return true;
}

bool UMMOCombatStateSubsystem::FindLatestRuntimeTeleport(
	const int64 EntityId, FMMOClientRuntimeTeleportView& OutTeleport) const
{
	OutTeleport = FMMOClientRuntimeTeleportView{};
	const FMMOClientRuntimeTeleportView* Found = RuntimeTeleports.FindByPredicate(
		[EntityId](const FMMOClientRuntimeTeleportView& Teleport)
		{
			return Teleport.Entity.EntityId == EntityId;
		});
	if (!Found) return false;
	OutTeleport = *Found;
	return true;
}

bool UMMOCombatStateSubsystem::FindRuntimeStatusLevel(
	const int64 EffectInstanceId, int32& OutStatusLevel) const
{
	OutStatusLevel = 0;
	const int32* Found = RuntimeStatusLevelByInstanceId.Find(EffectInstanceId);
	if (!Found) return false;
	OutStatusLevel = *Found;
	return true;
}

bool UMMOCombatStateSubsystem::FindRuntimeSkillCooldownState(
	const int64 SkillId, FMMOClientRuntimeSkillCooldownState& OutState) const
{
	OutState = FMMOClientRuntimeSkillCooldownState{};
	const FMMOClientRuntimeSkillCooldownState* Found =
		RuntimeSkillCooldowns.FindByPredicate(
			[SkillId](const FMMOClientRuntimeSkillCooldownState& State)
			{
				return State.SkillId == SkillId;
			});
	if (Found == nullptr) return false;
	OutState = *Found;
	return true;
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
