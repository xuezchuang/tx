#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Domain/WorldTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOWorldInteractionStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMONpcStateChangedSignature, int64, EntityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOLootStateChangedSignature, int64, LootInstanceId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOShopStateChangedSignature, int64, ShopId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOShopLedgerChangedSignature, int64, CharacterId);

// Canonical client-side views of server-owned world interaction aggregates.
// Blueprints can query copies but cannot mutate authoritative state.
UCLASS()
class GAMECORE_API UMMOWorldInteractionStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|NPC")
	FOnMMONpcStateChangedSignature OnNpcStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Loot")
	FOnMMOLootStateChangedSignature OnLootStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Shop")
	FOnMMOShopStateChangedSignature OnShopStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Shop")
	FOnMMOShopLedgerChangedSignature OnShopLedgerChanged;

	bool ApplyNpcSnapshot(const mmo::NpcInstanceState& Snapshot, FString& OutError);
	bool ApplyLootSnapshot(const mmo::LootInstanceState& Snapshot, FString& OutError);
	bool ApplyShopSnapshot(const mmo::ShopState& Snapshot, FString& OutError);
	bool ApplyShopPurchaseLedger(const mmo::ShopPurchaseLedgerState& Snapshot, FString& OutError);

	void ClearAuthoritativeWorldInteractionState();

	UFUNCTION(BlueprintPure, Category = "MMO|NPC")
	bool FindNpc(int64 EntityId, FMMOClientNpcInstance& OutNpc) const;

	UFUNCTION(BlueprintPure, Category = "MMO|NPC")
	bool FindClosestInteractableNpc(
		FVector WorldLocation, float MaximumDistance, FMMOClientNpcInstance& OutNpc) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Loot")
	bool FindLoot(int64 LootInstanceId, FMMOClientLootInstance& OutLoot) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Loot")
	bool IsLootExpired(int64 LootInstanceId, int64 ServerNowMs = 0) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Loot")
	TArray<FMMOClientLootItem> GetClaimableLootItems(
		int64 LootInstanceId, int64 CharacterId, int64 ServerNowMs = 0) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Loot")
	TArray<FMMOClientLootCurrency> GetClaimableLootCurrencies(
		int64 LootInstanceId, int64 CharacterId, int64 ServerNowMs = 0) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Shop")
	bool FindShop(int64 ShopId, FMMOClientShopState& OutShop) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Shop")
	bool FindShopPurchaseLedger(
		int64 CharacterId, FMMOClientShopPurchaseLedger& OutLedger) const;

private:
	void RebuildIndices();

	UPROPERTY(VisibleAnywhere, Category = "MMO|NPC")
	TArray<FMMOClientNpcInstance> Npcs;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Loot")
	TArray<FMMOClientLootInstance> LootInstances;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Shop")
	TArray<FMMOClientShopState> Shops;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Shop")
	TArray<FMMOClientShopPurchaseLedger> ShopPurchaseLedgers;

	TMap<int64, int32> NpcIndexByEntityId;
	TMap<int64, int32> LootIndexByInstanceId;
	TMap<int64, int32> ShopIndexById;
	TMap<int64, int32> LedgerIndexByCharacterId;
};
