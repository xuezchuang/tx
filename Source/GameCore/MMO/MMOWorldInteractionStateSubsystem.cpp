#include "MMO/MMOWorldInteractionStateSubsystem.h"

#include "Misc/DateTime.h"

#include <cmath>

namespace
{
	bool ToWorldInt64(const std::uint64_t Value, int64& OutValue)
	{
		if (Value > static_cast<std::uint64_t>(MAX_int64)) return false;
		OutValue = static_cast<int64>(Value);
		return true;
	}

	bool ToWorldEntityRef(const mmo::EntityRef& Source, FMMOClientEntityRef& OutValue)
	{
		if (!ToWorldInt64(Source.id.value, OutValue.EntityId)
			|| static_cast<std::uint8_t>(Source.kind)
				> static_cast<std::uint8_t>(mmo::EntityKind::Projectile)
			|| (!Source.id.isValid() && Source.kind != mmo::EntityKind::Unknown))
		{
			return false;
		}
		OutValue.Kind = static_cast<EMMOClientEntityKind>(Source.kind);
		return true;
	}

	int64 ResolveServerNowMs(int64 ServerNowMs)
	{
		if (ServerNowMs > 0) return ServerNowMs;
		const FDateTime Now = FDateTime::UtcNow();
		return Now.ToUnixTimestamp() * 1000 + Now.GetMillisecond();
	}

	bool BuildNpcView(const mmo::NpcInstanceState& Source,
		FMMOClientNpcInstance& OutValue, FString& OutError)
	{
		const mmo::Transform& Transform = Source.world_position.transform;
		const double Values[] = {
			Transform.position_centimeters.x, Transform.position_centimeters.y,
			Transform.position_centimeters.z, Transform.rotation.pitch,
			Transform.rotation.yaw, Transform.rotation.roll};
		if (!Source.entity_id.isValid() || !Source.definition_id.isValid()
			|| Source.revision == 0
			|| !ToWorldInt64(Source.entity_id.value, OutValue.EntityId)
			|| !ToWorldInt64(Source.definition_id.value, OutValue.DefinitionId)
			|| !ToWorldInt64(Source.world_position.map_id.value, OutValue.MapId)
			|| !ToWorldInt64(Source.world_position.zone_id.value, OutValue.ZoneId)
			|| !ToWorldInt64(Source.world_position.instance_id.value, OutValue.WorldInstanceId)
			|| !ToWorldInt64(Source.revision, OutValue.Revision))
		{
			OutError = TEXT("npc_identity_or_revision_invalid");
			return false;
		}
		for (const double Value : Values)
		{
			if (!std::isfinite(Value))
			{
				OutError = TEXT("npc_transform_invalid");
				return false;
			}
		}
		OutValue.Location = FVector(Transform.position_centimeters.x,
			Transform.position_centimeters.y, Transform.position_centimeters.z);
		OutValue.Rotation = FRotator(Transform.rotation.pitch,
			Transform.rotation.yaw, Transform.rotation.roll);
		OutValue.bInteractionEnabled = Source.interaction_enabled;
		return true;
	}

	bool BuildLootView(const mmo::LootInstanceState& Source,
		FMMOClientLootInstance& OutValue, FString& OutError)
	{
		if (!Source.loot_instance_id.isValid() || !Source.loot_table_id.isValid()
			|| !Source.source.id.isValid() || Source.revision == 0
			|| Source.created_at_ms < 0 || Source.expires_at_ms < 0
			|| (Source.created_at_ms != 0 && Source.expires_at_ms != 0
				&& Source.expires_at_ms < Source.created_at_ms)
			|| static_cast<std::uint8_t>(Source.ownership)
				> static_cast<std::uint8_t>(mmo::LootOwnership::MasterLoot)
			|| !ToWorldInt64(Source.loot_instance_id.value, OutValue.LootInstanceId)
			|| !ToWorldInt64(Source.loot_table_id.value, OutValue.LootTableId)
			|| !ToWorldEntityRef(Source.source, OutValue.Source)
			|| !ToWorldInt64(Source.revision, OutValue.Revision))
		{
			OutError = TEXT("loot_identity_or_revision_invalid");
			return false;
		}
		OutValue.Ownership = static_cast<EMMOClientLootOwnership>(Source.ownership);
		OutValue.CreatedAtMs = Source.created_at_ms;
		OutValue.ExpiresAtMs = Source.expires_at_ms;

		TSet<int64> EligibleCharacters;
		for (const mmo::CharacterId CharacterId : Source.eligible_characters)
		{
			int64 Value = 0;
			if (!CharacterId.isValid() || !ToWorldInt64(CharacterId.value, Value)
				|| EligibleCharacters.Contains(Value))
			{
				OutError = TEXT("loot_eligibility_invalid");
				return false;
			}
			EligibleCharacters.Add(Value);
			OutValue.EligibleCharacterIds.Add(Value);
		}

		TSet<std::uint32_t> EntryIds;
		for (const mmo::LootItemState& Item : Source.items)
		{
			int64 ReservedCharacterId = 0;
			if (Item.loot_entry_instance_id == 0 || !Item.item_id.isValid()
				|| Item.loot_entry_instance_id > static_cast<std::uint32_t>(MAX_int32)
				|| Item.quantity == 0 || Item.quantity > static_cast<std::uint32_t>(MAX_int32)
				|| !ToWorldInt64(Item.reserved_for_character_id.value, ReservedCharacterId)
				|| EntryIds.Contains(Item.loot_entry_instance_id)
				|| static_cast<std::uint8_t>(Item.state)
					> static_cast<std::uint8_t>(mmo::LootEntryState::Expired))
			{
				OutError = TEXT("loot_item_invalid");
				return false;
			}
			EntryIds.Add(Item.loot_entry_instance_id);
			FMMOClientLootItem View;
			View.EntryInstanceId = static_cast<int32>(Item.loot_entry_instance_id);
			View.ItemId = Item.item_id.value;
			View.Quantity = static_cast<int32>(Item.quantity);
			View.State = static_cast<EMMOClientLootEntryState>(Item.state);
			View.ReservedForCharacterId = ReservedCharacterId;
			OutValue.Items.Add(View);
		}
		for (const mmo::LootCurrencyState& Currency : Source.currencies)
		{
			int64 ReservedCharacterId = 0;
			if (Currency.loot_entry_instance_id == 0 || !Currency.currency_id.isValid()
				|| Currency.loot_entry_instance_id > static_cast<std::uint32_t>(MAX_int32)
				|| Currency.amount <= 0
				|| !ToWorldInt64(Currency.reserved_for_character_id.value, ReservedCharacterId)
				|| EntryIds.Contains(Currency.loot_entry_instance_id)
				|| static_cast<std::uint8_t>(Currency.state)
					> static_cast<std::uint8_t>(mmo::LootEntryState::Expired))
			{
				OutError = TEXT("loot_currency_invalid");
				return false;
			}
			EntryIds.Add(Currency.loot_entry_instance_id);
			FMMOClientLootCurrency View;
			View.EntryInstanceId = static_cast<int32>(Currency.loot_entry_instance_id);
			View.CurrencyId = Currency.currency_id.value;
			View.Amount = Currency.amount;
			View.State = static_cast<EMMOClientLootEntryState>(Currency.state);
			View.ReservedForCharacterId = ReservedCharacterId;
			OutValue.Currencies.Add(View);
		}
		return true;
	}

	bool BuildShopView(const mmo::ShopState& Source,
		FMMOClientShopState& OutValue, FString& OutError)
	{
		if (!Source.shop_id.isValid() || Source.revision == 0
			|| !ToWorldInt64(Source.shop_id.value, OutValue.ShopId)
			|| !ToWorldInt64(Source.revision, OutValue.Revision))
		{
			OutError = TEXT("shop_identity_or_revision_invalid");
			return false;
		}
		TSet<std::uint32_t> OfferIds;
		for (const mmo::ShopOfferState& Offer : Source.offers)
		{
			if (!Offer.offer_id.isValid()
				|| Offer.remaining_stock > static_cast<std::uint32_t>(MAX_int32)
				|| Offer.next_restock_at_ms < 0
				|| OfferIds.Contains(Offer.offer_id.value))
			{
				OutError = TEXT("shop_offer_state_invalid");
				return false;
			}
			OfferIds.Add(Offer.offer_id.value);
			FMMOClientShopOfferState View;
			View.OfferId = Offer.offer_id.value;
			View.RemainingStock = static_cast<int32>(Offer.remaining_stock);
			View.NextRestockAtMs = Offer.next_restock_at_ms;
			OutValue.Offers.Add(View);
		}
		return true;
	}

	bool BuildLedgerView(const mmo::ShopPurchaseLedgerState& Source,
		FMMOClientShopPurchaseLedger& OutValue, FString& OutError)
	{
		if (!Source.character_id.isValid() || Source.revision == 0
			|| !ToWorldInt64(Source.character_id.value, OutValue.CharacterId)
			|| !ToWorldInt64(Source.revision, OutValue.Revision))
		{
			OutError = TEXT("shop_ledger_identity_or_revision_invalid");
			return false;
		}
		TSet<std::uint64_t> Keys;
		for (const mmo::ShopOfferPurchaseLedgerEntryState& Entry : Source.entries)
		{
			const std::uint64_t Key = (static_cast<std::uint64_t>(Entry.shop_id.value) << 32u)
				| Entry.offer_id.value;
			if (!Entry.shop_id.isValid() || !Entry.offer_id.isValid()
				|| Entry.purchased_quantity > static_cast<std::uint32_t>(MAX_int32)
				|| Entry.window_started_at_ms < 0 || Entry.next_reset_at_ms < 0
				|| (Entry.window_started_at_ms != 0 && Entry.next_reset_at_ms != 0
					&& Entry.next_reset_at_ms < Entry.window_started_at_ms)
				|| Keys.Contains(Key))
			{
				OutError = TEXT("shop_ledger_entry_invalid");
				return false;
			}
			Keys.Add(Key);
			FMMOClientShopPurchaseLedgerEntry View;
			View.ShopId = Entry.shop_id.value;
			View.OfferId = Entry.offer_id.value;
			View.PurchasedQuantity = static_cast<int32>(Entry.purchased_quantity);
			View.WindowStartedAtMs = Entry.window_started_at_ms;
			View.NextResetAtMs = Entry.next_reset_at_ms;
			OutValue.Entries.Add(View);
		}
		return true;
	}
}

void UMMOWorldInteractionStateSubsystem::Deinitialize()
{
	ClearAuthoritativeWorldInteractionState();
	Super::Deinitialize();
}

bool UMMOWorldInteractionStateSubsystem::ApplyNpcSnapshot(
	const mmo::NpcInstanceState& Snapshot, FString& OutError)
{
	FMMOClientNpcInstance View;
	if (!BuildNpcView(Snapshot, View, OutError)) return false;
	if (const int32* Index = NpcIndexByEntityId.Find(View.EntityId))
	{
		if (View.Revision < Npcs[*Index].Revision)
		{
			OutError = TEXT("npc_revision_regressed");
			return false;
		}
		Npcs[*Index] = View;
	}
	else Npcs.Add(View);
	RebuildIndices();
	OnNpcStateChanged.Broadcast(View.EntityId);
	OutError.Reset();
	return true;
}

bool UMMOWorldInteractionStateSubsystem::ApplyLootSnapshot(
	const mmo::LootInstanceState& Snapshot, FString& OutError)
{
	FMMOClientLootInstance View;
	if (!BuildLootView(Snapshot, View, OutError)) return false;
	if (const int32* Index = LootIndexByInstanceId.Find(View.LootInstanceId))
	{
		if (View.Revision < LootInstances[*Index].Revision)
		{
			OutError = TEXT("loot_revision_regressed");
			return false;
		}
		LootInstances[*Index] = View;
	}
	else LootInstances.Add(View);
	RebuildIndices();
	OnLootStateChanged.Broadcast(View.LootInstanceId);
	OutError.Reset();
	return true;
}

bool UMMOWorldInteractionStateSubsystem::ApplyShopSnapshot(
	const mmo::ShopState& Snapshot, FString& OutError)
{
	FMMOClientShopState View;
	if (!BuildShopView(Snapshot, View, OutError)) return false;
	if (const int32* Index = ShopIndexById.Find(View.ShopId))
	{
		if (View.Revision < Shops[*Index].Revision)
		{
			OutError = TEXT("shop_revision_regressed");
			return false;
		}
		Shops[*Index] = View;
	}
	else Shops.Add(View);
	RebuildIndices();
	OnShopStateChanged.Broadcast(View.ShopId);
	OutError.Reset();
	return true;
}

bool UMMOWorldInteractionStateSubsystem::ApplyShopPurchaseLedger(
	const mmo::ShopPurchaseLedgerState& Snapshot, FString& OutError)
{
	FMMOClientShopPurchaseLedger View;
	if (!BuildLedgerView(Snapshot, View, OutError)) return false;
	if (const int32* Index = LedgerIndexByCharacterId.Find(View.CharacterId))
	{
		if (View.Revision < ShopPurchaseLedgers[*Index].Revision)
		{
			OutError = TEXT("shop_ledger_revision_regressed");
			return false;
		}
		ShopPurchaseLedgers[*Index] = View;
	}
	else ShopPurchaseLedgers.Add(View);
	RebuildIndices();
	OnShopLedgerChanged.Broadcast(View.CharacterId);
	OutError.Reset();
	return true;
}

void UMMOWorldInteractionStateSubsystem::ClearAuthoritativeWorldInteractionState()
{
	const bool bHadState = !Npcs.IsEmpty() || !LootInstances.IsEmpty()
		|| !Shops.IsEmpty() || !ShopPurchaseLedgers.IsEmpty();
	Npcs.Reset();
	LootInstances.Reset();
	Shops.Reset();
	ShopPurchaseLedgers.Reset();
	RebuildIndices();
	if (bHadState)
	{
		OnNpcStateChanged.Broadcast(0);
		OnLootStateChanged.Broadcast(0);
		OnShopStateChanged.Broadcast(0);
		OnShopLedgerChanged.Broadcast(0);
	}
}

bool UMMOWorldInteractionStateSubsystem::FindNpc(
	const int64 EntityId, FMMOClientNpcInstance& OutNpc) const
{
	OutNpc = FMMOClientNpcInstance{};
	const int32* Index = NpcIndexByEntityId.Find(EntityId);
	if (!Index || !Npcs.IsValidIndex(*Index)) return false;
	OutNpc = Npcs[*Index];
	return true;
}

bool UMMOWorldInteractionStateSubsystem::FindClosestInteractableNpc(
	const FVector WorldLocation, const float MaximumDistance, FMMOClientNpcInstance& OutNpc) const
{
	OutNpc = FMMOClientNpcInstance{};
	if (WorldLocation.ContainsNaN() || !FMath::IsFinite(MaximumDistance)
		|| MaximumDistance <= 0.0f) return false;
	const double MaximumDistanceSquared = FMath::Square(static_cast<double>(MaximumDistance));
	double BestDistanceSquared = MaximumDistanceSquared;
	bool bFound = false;
	for (const FMMOClientNpcInstance& Npc : Npcs)
	{
		if (!Npc.bInteractionEnabled) continue;
		const double DistanceSquared = FVector::DistSquared(WorldLocation, Npc.Location);
		if (DistanceSquared <= BestDistanceSquared)
		{
			BestDistanceSquared = DistanceSquared;
			OutNpc = Npc;
			bFound = true;
		}
	}
	return bFound;
}

bool UMMOWorldInteractionStateSubsystem::FindLoot(
	const int64 LootInstanceId, FMMOClientLootInstance& OutLoot) const
{
	OutLoot = FMMOClientLootInstance{};
	const int32* Index = LootIndexByInstanceId.Find(LootInstanceId);
	if (!Index || !LootInstances.IsValidIndex(*Index)) return false;
	OutLoot = LootInstances[*Index];
	return true;
}

bool UMMOWorldInteractionStateSubsystem::IsLootExpired(
	const int64 LootInstanceId, const int64 ServerNowMs) const
{
	FMMOClientLootInstance Loot;
	return FindLoot(LootInstanceId, Loot) && Loot.ExpiresAtMs > 0
		&& ResolveServerNowMs(ServerNowMs) >= Loot.ExpiresAtMs;
}

TArray<FMMOClientLootItem> UMMOWorldInteractionStateSubsystem::GetClaimableLootItems(
	const int64 LootInstanceId, const int64 CharacterId, const int64 ServerNowMs) const
{
	TArray<FMMOClientLootItem> Result;
	FMMOClientLootInstance Loot;
	if (CharacterId <= 0 || !FindLoot(LootInstanceId, Loot)
		|| IsLootExpired(LootInstanceId, ServerNowMs)
		|| (!Loot.EligibleCharacterIds.IsEmpty()
			&& !Loot.EligibleCharacterIds.Contains(CharacterId))) return Result;
	for (const FMMOClientLootItem& Item : Loot.Items)
	{
		if (Item.State == EMMOClientLootEntryState::Available
			&& (Item.ReservedForCharacterId == 0
				|| Item.ReservedForCharacterId == CharacterId)) Result.Add(Item);
	}
	return Result;
}

TArray<FMMOClientLootCurrency> UMMOWorldInteractionStateSubsystem::GetClaimableLootCurrencies(
	const int64 LootInstanceId, const int64 CharacterId, const int64 ServerNowMs) const
{
	TArray<FMMOClientLootCurrency> Result;
	FMMOClientLootInstance Loot;
	if (CharacterId <= 0 || !FindLoot(LootInstanceId, Loot)
		|| IsLootExpired(LootInstanceId, ServerNowMs)
		|| (!Loot.EligibleCharacterIds.IsEmpty()
			&& !Loot.EligibleCharacterIds.Contains(CharacterId))) return Result;
	for (const FMMOClientLootCurrency& Currency : Loot.Currencies)
	{
		if (Currency.State == EMMOClientLootEntryState::Available
			&& (Currency.ReservedForCharacterId == 0
				|| Currency.ReservedForCharacterId == CharacterId)) Result.Add(Currency);
	}
	return Result;
}

bool UMMOWorldInteractionStateSubsystem::FindShop(
	const int64 ShopId, FMMOClientShopState& OutShop) const
{
	OutShop = FMMOClientShopState{};
	const int32* Index = ShopIndexById.Find(ShopId);
	if (!Index || !Shops.IsValidIndex(*Index)) return false;
	OutShop = Shops[*Index];
	return true;
}

bool UMMOWorldInteractionStateSubsystem::FindShopPurchaseLedger(
	const int64 CharacterId, FMMOClientShopPurchaseLedger& OutLedger) const
{
	OutLedger = FMMOClientShopPurchaseLedger{};
	const int32* Index = LedgerIndexByCharacterId.Find(CharacterId);
	if (!Index || !ShopPurchaseLedgers.IsValidIndex(*Index)) return false;
	OutLedger = ShopPurchaseLedgers[*Index];
	return true;
}

void UMMOWorldInteractionStateSubsystem::RebuildIndices()
{
	NpcIndexByEntityId.Reset();
	LootIndexByInstanceId.Reset();
	ShopIndexById.Reset();
	LedgerIndexByCharacterId.Reset();
	for (int32 Index = 0; Index < Npcs.Num(); ++Index)
		NpcIndexByEntityId.Add(Npcs[Index].EntityId, Index);
	for (int32 Index = 0; Index < LootInstances.Num(); ++Index)
		LootIndexByInstanceId.Add(LootInstances[Index].LootInstanceId, Index);
	for (int32 Index = 0; Index < Shops.Num(); ++Index)
		ShopIndexById.Add(Shops[Index].ShopId, Index);
	for (int32 Index = 0; Index < ShopPurchaseLedgers.Num(); ++Index)
		LedgerIndexByCharacterId.Add(ShopPurchaseLedgers[Index].CharacterId, Index);
}
