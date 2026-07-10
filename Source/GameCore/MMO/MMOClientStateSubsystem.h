#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "MMO/Domain/CharacterBootstrapTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include <optional>

#include "MMOClientStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOClientStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMMOClientStateRejectedSignature, const FString&, Reason);

UCLASS()
class GAMECORE_API UMMOClientStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|State")
	FOnMMOClientStateChangedSignature OnStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|State")
	FOnMMOClientStateRejectedSignature OnStateRejected;

	// C++ transport adapters hand decoded domain results to these methods. The
	// subsystem validates and commits atomically; Blueprint never mutates the
	// canonical state directly.
	bool ApplyCharacterBootstrap(const mmo::CharacterBootstrapResult& Result, FString& OutError);
	bool ApplyEquipItemResult(const mmo::EquipItemResult& Result, FString& OutError);

	void ClearAuthoritativeState();

	UFUNCTION(BlueprintPure, Category = "MMO|State")
	bool HasAuthoritativeState() const { return Snapshot.has_value(); }

	UFUNCTION(BlueprintPure, Category = "MMO|State")
	FMMOClientCharacterStateView GetStateView() const { return StateView; }
	const FMMOClientCharacterStateView& GetStateViewRef() const { return StateView; }

	UFUNCTION(BlueprintPure, Category = "MMO|State")
	FMMOClientCharacterSummary GetCharacterSummary() const { return StateView.Character; }

	UFUNCTION(BlueprintPure, Category = "MMO|State")
	bool FindItemInstance(int64 InstanceId, FMMOClientItemInstance& OutItem) const;

	UFUNCTION(BlueprintPure, Category = "MMO|State")
	bool FindInventoryContainer(int64 ContainerId, FMMOClientInventoryContainer& OutContainer) const;

	UFUNCTION(BlueprintPure, Category = "MMO|State")
	bool FindInventorySlotByItem(int64 InstanceId, FMMOClientInventorySlot& OutSlot, int64& OutContainerId) const;

	UFUNCTION(BlueprintPure, Category = "MMO|State")
	bool FindEquippedItem(EMMOClientEquipmentSlot Slot, FMMOClientEquippedItem& OutItem) const;

	const mmo::CharacterBootstrapSnapshot* GetDomainSnapshot() const
	{
		return Snapshot ? &*Snapshot : nullptr;
	}

private:
	bool BuildStateView(const mmo::CharacterBootstrapSnapshot& InSnapshot,
		FMMOClientCharacterStateView& OutView, FString& OutError) const;
	bool Reject(const FString& Reason, FString& OutError);
	void RebuildIndices();

	UPROPERTY(VisibleAnywhere, Category = "MMO|State")
	FMMOClientCharacterStateView StateView;

	std::optional<mmo::CharacterBootstrapSnapshot> Snapshot;
	TMap<int64, int32> ItemIndexByInstanceId;
	TMap<int64, int32> ContainerIndexById;
	TMap<uint8, int32> EquipmentIndexBySlot;
};
