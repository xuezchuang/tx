#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOClientTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOClientTargetingSubsystem.generated.h"

class UMMOCombatStateSubsystem;
class UMMOWorldInteractionStateSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOCurrentTargetChangedSignature, const FMMOClientTargetSelection&, Target);

// Client-owned selection over server-owned entity snapshots. It never changes
// combat state and never treats selection as proof that a target is attackable.
UCLASS()
class GAMECLIENT_API UMMOClientTargetingSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Target")
	FOnMMOCurrentTargetChangedSignature OnCurrentTargetChanged;

	UFUNCTION(BlueprintCallable, Category = "MMO|Target")
	bool SelectEntity(FMMOClientEntityRef Entity, FVector ViewerLocation, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Target")
	bool SelectBestMonster(FVector ViewOrigin, FVector ViewDirection,
		float MaximumDistance, float MinimumAimDot, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Target")
	bool RefreshCurrentTarget(FVector ViewerLocation);

	UFUNCTION(BlueprintCallable, Category = "MMO|Target")
	void ClearCurrentTarget();

	UFUNCTION(BlueprintPure, Category = "MMO|Target")
	bool HasCurrentTarget() const { return CurrentTarget.bValid; }

	UFUNCTION(BlueprintPure, Category = "MMO|Target")
	FMMOClientTargetSelection GetCurrentTarget() const { return CurrentTarget; }

	UFUNCTION(BlueprintPure, Category = "MMO|Target")
	bool BuildCurrentEntityTargetSpec(FMMOClientTargetSpec& OutTarget) const;

private:
	UFUNCTION()
	void HandleMonsterStateChanged(int64 EntityId);

	UFUNCTION()
	void HandleNpcStateChanged(int64 EntityId);

	bool ResolveEntity(FMMOClientEntityRef Entity, FVector& OutLocation,
		EMMOClientTargetDisposition& OutDisposition) const;
	void CommitTarget(const FMMOClientEntityRef& Entity, const FVector& Location,
		EMMOClientTargetDisposition Disposition, const FVector& ViewerLocation);

	UPROPERTY(VisibleAnywhere, Category = "MMO|Target")
	FMMOClientTargetSelection CurrentTarget;

	TWeakObjectPtr<UMMOCombatStateSubsystem> CombatStateSubsystem;
	TWeakObjectPtr<UMMOWorldInteractionStateSubsystem> WorldStateSubsystem;
};
