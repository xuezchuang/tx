#pragma once

#include "CoreMinimal.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "UObject/Object.h"
#include "MMOClientViewModel.generated.h"

class ULocalPlayer;
class UMMOClientBusinessSubsystem;
class UMMOClientViewModelSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOClientViewModelChangedSignature);

// Long-lived reactive model for a page/HUD slice. Concrete business view
// models subscribe to stores in OnActivated and expose only presentation-ready
// data to widgets. Widgets never need to locate canonical subsystems directly.
UCLASS(Abstract, Blueprintable)
class GAMECLIENT_API UMMOClientViewModel : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "MMO|ViewModel")
	FOnMMOClientViewModelChangedSignature OnChanged;

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	void Activate();

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	void Deactivate();

	UFUNCTION(BlueprintPure, Category = "MMO|ViewModel")
	bool IsActive() const { return bActive; }

	UFUNCTION(BlueprintPure, Category = "MMO|ViewModel")
	EMMOClientViewLoadState GetLoadState() const { return LoadState; }

	UFUNCTION(BlueprintPure, Category = "MMO|ViewModel")
	FMMOClientError GetError() const { return Error; }

	UFUNCTION(BlueprintPure, Category = "MMO|ViewModel")
	int64 GetDataRevision() const { return DataRevision; }

	UFUNCTION(BlueprintPure, Category = "MMO|ViewModel")
	TArray<FMMOClientOperation> GetPendingOperations() const;

	UMMOClientBusinessSubsystem* GetBusinessRuntime() const;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "MMO|ViewModel")
	FName FeatureId;

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	void SetLoadState(EMMOClientViewLoadState NewState);

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	void SetError(const FMMOClientError& NewError);

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	void ClearError();

	UFUNCTION(BlueprintCallable, Category = "MMO|ViewModel")
	void NotifyDataChanged();

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|ViewModel")
	void OnActivated();
	virtual void OnActivated_Implementation();

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|ViewModel")
	void OnDeactivated();
	virtual void OnDeactivated_Implementation();

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|ViewModel")
	void OnSessionChanged(EMMOClientSessionPhase OldPhase,
		const FMMOClientSessionContext& Context);
	virtual void OnSessionChanged_Implementation(
		EMMOClientSessionPhase OldPhase, const FMMOClientSessionContext& Context);

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|ViewModel")
	void OnSessionContextChanged(const FMMOClientSessionContext& OldContext,
		const FMMOClientSessionContext& NewContext);
	virtual void OnSessionContextChanged_Implementation(
		const FMMOClientSessionContext& OldContext,
		const FMMOClientSessionContext& NewContext);

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|ViewModel")
	void OnRuntimeModeChanged(EMMOClientRuntimeMode OldMode,
		EMMOClientRuntimeMode NewMode);
	virtual void OnRuntimeModeChanged_Implementation(
		EMMOClientRuntimeMode OldMode, EMMOClientRuntimeMode NewMode);

	UFUNCTION(BlueprintNativeEvent, Category = "MMO|ViewModel")
	void OnTrackedOperationChanged(const FMMOClientOperation& Operation);
	virtual void OnTrackedOperationChanged_Implementation(
		const FMMOClientOperation& Operation);

private:
	friend class UMMOClientViewModelSubsystem;
	void InitializeInternal(ULocalPlayer* InLocalPlayer);

	UFUNCTION()
	void HandleSessionChanged(EMMOClientSessionPhase OldPhase,
		const FMMOClientSessionContext& Context);

	UFUNCTION()
	void HandleSessionContextChanged(const FMMOClientSessionContext& OldContext,
		const FMMOClientSessionContext& NewContext);

	UFUNCTION()
	void HandleRuntimeModeChanged(EMMOClientRuntimeMode OldMode,
		EMMOClientRuntimeMode NewMode);

	UFUNCTION()
	void HandleOperationChanged(const FMMOClientOperation& Operation);

	TWeakObjectPtr<ULocalPlayer> LocalPlayer;

	UPROPERTY(VisibleAnywhere, Category = "MMO|ViewModel")
	EMMOClientViewLoadState LoadState = EMMOClientViewLoadState::Inactive;

	UPROPERTY(VisibleAnywhere, Category = "MMO|ViewModel")
	FMMOClientError Error;

	UPROPERTY(VisibleAnywhere, Category = "MMO|ViewModel")
	int64 DataRevision = 0;

	bool bActive = false;
	bool bLifecycleCallbackActive = false;
};
