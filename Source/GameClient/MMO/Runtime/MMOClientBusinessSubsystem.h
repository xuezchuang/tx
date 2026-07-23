#pragma once

#include "CoreMinimal.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "MMOClientBusinessSubsystem.generated.h"

class UMMOClientFeature;
class UMMONetworkSubsystem;
enum class EMMONetworkState : uint8;
namespace mmo
{
	struct CharacterBootstrapResult;
}
namespace mmo::world_session_wire
{
	struct WorldSessionDescriptor;
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMMOClientSessionPhaseChangedSignature,
	EMMOClientSessionPhase, OldPhase,
	const FMMOClientSessionContext&, Context);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMMOClientSessionContextChangedSignature,
	const FMMOClientSessionContext&, OldContext,
	const FMMOClientSessionContext&, NewContext);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMMOClientRuntimeModeChangedSignature,
	EMMOClientRuntimeMode, OldMode,
	EMMOClientRuntimeMode, NewMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOClientFeatureStateChangedSignature,
	const FMMOClientFeatureState&, Feature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOClientOperationChangedSignature,
	const FMMOClientOperation&, Operation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnMMOClientRuntimeResetSignature,
	EMMOClientResetReason, Reason,
	int64, NewSessionEpoch);

// Application-level coordinator for client business state. Transport reports
// connectivity here; features own business reducers; UI observes session,
// feature and operation state through this single runtime.
UCLASS()
class GAMECLIENT_API UMMOClientBusinessSubsystem
	: public UGameInstanceSubsystem
	, public FTickableGameObject
{
	GENERATED_BODY()

public:
	UMMOClientBusinessSubsystem();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void BeginDestroy() override;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableWhenPaused() const override { return true; }

	UPROPERTY(BlueprintAssignable, Category = "MMO|Business")
	FOnMMOClientSessionPhaseChangedSignature OnSessionPhaseChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Business")
	FOnMMOClientSessionContextChangedSignature OnSessionContextChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Business")
	FOnMMOClientRuntimeModeChangedSignature OnRuntimeModeChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Business")
	FOnMMOClientFeatureStateChangedSignature OnFeatureStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Business")
	FOnMMOClientOperationChangedSignature OnOperationChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Business")
	FOnMMOClientRuntimeResetSignature OnRuntimeReset;

	UFUNCTION(BlueprintPure, Category = "MMO|Business")
	FMMOClientSessionContext GetSessionContext() const { return Session; }

	UFUNCTION(BlueprintPure, Category = "MMO|Business")
	EMMOClientSessionPhase GetSessionPhase() const { return Session.Phase; }

	UFUNCTION(BlueprintPure, Category = "MMO|Business")
	int64 GetSessionEpoch() const { return Session.SessionEpoch; }

	UFUNCTION(BlueprintPure, Category = "MMO|Business")
	bool IsSessionInvalidating() const { return bInvalidatingSession; }

	UFUNCTION(BlueprintCallable, Category = "MMO|Business")
	bool SetRuntimeMode(EMMOClientRuntimeMode Mode, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Business")
	bool NotifyAuthenticationStarted(FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Business")
	bool NotifyAccountAuthenticated(int64 AccountId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Business")
	bool BeginWorldEntry(int64 CharacterId, int64 WorldInstanceId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Business")
	bool NotifyWorldReady(int64 EntityId, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Business")
	bool LeaveWorld(FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Business")
	void EndSession();

	UFUNCTION(BlueprintPure, Category = "MMO|Feature")
	bool HasFeature(FName FeatureId) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Feature")
	bool GetFeatureState(FName FeatureId, FMMOClientFeatureState& OutFeature) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Feature")
	TArray<FMMOClientFeatureState> GetFeatureStates() const;

	bool RegisterNativeFeature(
		FName FeatureId,
		EMMOClientFeatureScope Scope,
		const TArray<FName>& Dependencies,
		const FSimpleDelegate& ResetDelegate,
		FString& OutError,
		EMMOClientFeatureStatus InitialStatus = EMMOClientFeatureStatus::Ready);
	bool RegisterFeatureObject(UMMOClientFeature* Feature, FString& OutError);
	bool UnregisterFeature(FName FeatureId);
	bool SetFeatureStatus(FName FeatureId, EMMOClientFeatureStatus Status, FName ErrorReason = NAME_None);

	UFUNCTION(BlueprintCallable, Category = "MMO|Operation")
	int64 BeginOperation(
		FName FeatureId,
		FName Action,
		const FString& CorrelationKey,
		float TimeoutSeconds,
		bool bAllowDuplicate,
		FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Operation")
	bool MarkOperationDispatching(int64 OperationId);

	UFUNCTION(BlueprintCallable, Category = "MMO|Operation")
	bool MarkOperationAwaitingServer(int64 OperationId);

	UFUNCTION(BlueprintCallable, Category = "MMO|Operation")
	bool CompleteOperation(int64 OperationId, int64 AuthoritativeRevision = 0);

	UFUNCTION(BlueprintCallable, Category = "MMO|Operation")
	bool FailOperation(int64 OperationId, const FMMOClientError& Error);

	UFUNCTION(BlueprintCallable, Category = "MMO|Operation")
	bool CancelOperation(int64 OperationId, FName ReasonKey = NAME_None);

	UFUNCTION(BlueprintPure, Category = "MMO|Operation")
	bool GetOperation(int64 OperationId, FMMOClientOperation& OutOperation) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Operation")
	TArray<FMMOClientOperation> GetActiveOperations(FName FeatureId = NAME_None) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Operation")
	TArray<FMMOClientOperation> GetRecentOperations(int32 MaximumEntries = 32) const;

	void ResetFeaturesFromScope(EMMOClientFeatureScope Scope, EMMOClientResetReason Reason);

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FMMOClientBusinessRuntimeTest;
	friend class FMMOClientBusinessTransportLifecycleTest;
#endif

	struct FRegisteredFeature
	{
		FMMOClientFeatureState State;
		FSimpleDelegate ResetDelegate;
		TWeakObjectPtr<UMMOClientFeature> FeatureObject;
	};

	void InitializeBuiltInFeatures(FSubsystemCollectionBase& Collection);
	void InitializeConfiguredFeatures();
	void ActivateConfiguredFeatures();
	void HandleNetworkStateChanged(EMMONetworkState OldState, EMMONetworkState NewState);
	void HandleCharacterBootstrap(
		const mmo::CharacterBootstrapResult& Result);
	void HandleWorldSessionDescriptor(
		const mmo::world_session_wire::WorldSessionDescriptor& Descriptor);
	void TransitionSession(EMMOClientSessionPhase NewPhase);
	void TransitionSessionForReset(EMMOClientSessionPhase NewPhase);
	void BroadcastSessionContextIfChanged();
	void InvalidateSession(EMMOClientFeatureScope Scope, EMMOClientResetReason Reason);
	void FailActiveOperationsForScope(EMMOClientFeatureScope Scope, FName ReasonKey, bool bRetryable);
	void ExpireOperations(double CurrentTimeSeconds);
	bool FailOperationInternal(int64 OperationId, const FMMOClientError& Error);
	void FinalizeOperation(FMMOClientOperation& Operation);
	void TrimOperationHistory();
	bool CanSubmitOperation(const FRegisteredFeature& Feature, FString& OutError) const;
	FString MakeOperationCorrelationKey(FName FeatureId, FName Action, const FString& CorrelationKey) const;
	int64 AllocateOperationId();
	static int64 UtcNowMs();

	FMMOClientSessionContext Session;
	FMMOClientSessionContext LastBroadcastSessionContext;
	TMap<FName, FRegisteredFeature> Features;
	TArray<FName> FeatureRegistrationOrder;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMMOClientFeature>> FeatureObjects;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMMOClientFeature>> PendingConfiguredFeatureObjects;

	TMap<int64, FMMOClientOperation> Operations;
	TMap<int64, double> OperationDeadlines;
	TMap<FString, int64> ActiveOperationsByCorrelation;
	TArray<int64> CompletedOperationOrder;
	int64 NextOperationId = 1;

	TWeakObjectPtr<UMMONetworkSubsystem> NetworkSubsystem;
	FDelegateHandle NetworkStateChangedHandle;
	FDelegateHandle CharacterBootstrapHandle;
	FDelegateHandle WorldSessionDescriptorHandle;
	int64 LastWorldSessionIssuedAtMs = 0;
	bool bInitialized = false;
	bool bConfiguredFeaturesActivated = false;
	bool bDisconnectStateInvalidated = false;
	bool bManualDisconnectInProgress = false;
	bool bInvalidatingSession = false;
	bool bHasPendingResetPhaseBroadcast = false;
	EMMOClientSessionPhase PendingResetOldPhase = EMMOClientSessionPhase::Offline;
	bool bFeatureRegistryCallbackActive = false;
	bool bSessionCallbackActive = false;
	bool bHasPendingNetworkStateChange = false;
	EMMONetworkState PendingNetworkOldState{};
	EMMONetworkState PendingNetworkNewState{};
};
