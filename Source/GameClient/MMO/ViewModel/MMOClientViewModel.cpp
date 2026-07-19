#include "MMO/ViewModel/MMOClientViewModel.h"

#include "MMO/Runtime/MMOClientBusinessSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"

void UMMOClientViewModel::InitializeInternal(ULocalPlayer* InLocalPlayer)
{
	check(!LocalPlayer.IsValid());
	LocalPlayer = InLocalPlayer;
}

void UMMOClientViewModel::Activate()
{
	if (bActive || bLifecycleCallbackActive || !LocalPlayer.IsValid()) return;
	{
		TGuardValue<bool> LifecycleGuard(bLifecycleCallbackActive, true);
		bActive = true;
		if (UMMOClientBusinessSubsystem* Runtime = GetBusinessRuntime())
		{
			Runtime->OnSessionPhaseChanged.AddDynamic(
				this, &UMMOClientViewModel::HandleSessionChanged);
			Runtime->OnSessionContextChanged.AddDynamic(
				this, &UMMOClientViewModel::HandleSessionContextChanged);
			Runtime->OnRuntimeModeChanged.AddDynamic(
				this, &UMMOClientViewModel::HandleRuntimeModeChanged);
			Runtime->OnOperationChanged.AddDynamic(
				this, &UMMOClientViewModel::HandleOperationChanged);
		}
		LoadState = EMMOClientViewLoadState::Loading;
		OnActivated();
	}
	OnChanged.Broadcast();
}

void UMMOClientViewModel::Deactivate()
{
	if (!bActive || bLifecycleCallbackActive) return;
	{
		TGuardValue<bool> LifecycleGuard(bLifecycleCallbackActive, true);
		bActive = false;
		if (UMMOClientBusinessSubsystem* Runtime = GetBusinessRuntime())
		{
			Runtime->OnSessionPhaseChanged.RemoveDynamic(
				this, &UMMOClientViewModel::HandleSessionChanged);
			Runtime->OnSessionContextChanged.RemoveDynamic(
				this, &UMMOClientViewModel::HandleSessionContextChanged);
			Runtime->OnRuntimeModeChanged.RemoveDynamic(
				this, &UMMOClientViewModel::HandleRuntimeModeChanged);
			Runtime->OnOperationChanged.RemoveDynamic(
				this, &UMMOClientViewModel::HandleOperationChanged);
		}
		OnDeactivated();
		LoadState = EMMOClientViewLoadState::Inactive;
		Error = {};
	}
	OnChanged.Broadcast();
}

TArray<FMMOClientOperation> UMMOClientViewModel::GetPendingOperations() const
{
	const UMMOClientBusinessSubsystem* Runtime = GetBusinessRuntime();
	return Runtime ? Runtime->GetActiveOperations(FeatureId) : TArray<FMMOClientOperation>();
}

UMMOClientBusinessSubsystem* UMMOClientViewModel::GetBusinessRuntime() const
{
	const ULocalPlayer* Player = LocalPlayer.Get();
	UGameInstance* GameInstance = Player ? Player->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>() : nullptr;
}

void UMMOClientViewModel::SetLoadState(EMMOClientViewLoadState NewState)
{
	if (LoadState == NewState) return;
	LoadState = NewState;
	OnChanged.Broadcast();
}

void UMMOClientViewModel::SetError(const FMMOClientError& NewError)
{
	Error = NewError;
	LoadState = EMMOClientViewLoadState::Error;
	OnChanged.Broadcast();
}

void UMMOClientViewModel::ClearError()
{
	if (!Error.IsSet()) return;
	Error = {};
	OnChanged.Broadcast();
}

void UMMOClientViewModel::NotifyDataChanged()
{
	DataRevision = DataRevision >= MAX_int64 ? 1 : DataRevision + 1;
	if (LoadState == EMMOClientViewLoadState::Loading
		|| LoadState == EMMOClientViewLoadState::Inactive)
	{
		LoadState = EMMOClientViewLoadState::Ready;
	}
	OnChanged.Broadcast();
}

void UMMOClientViewModel::OnActivated_Implementation()
{
}

void UMMOClientViewModel::OnDeactivated_Implementation()
{
}

void UMMOClientViewModel::OnSessionChanged_Implementation(
	EMMOClientSessionPhase OldPhase, const FMMOClientSessionContext& Context)
{
	(void)OldPhase;
	(void)Context;
}

void UMMOClientViewModel::OnSessionContextChanged_Implementation(
	const FMMOClientSessionContext& OldContext,
	const FMMOClientSessionContext& NewContext)
{
	(void)OldContext;
	(void)NewContext;
}

void UMMOClientViewModel::OnTrackedOperationChanged_Implementation(
	const FMMOClientOperation& Operation)
{
	(void)Operation;
}

void UMMOClientViewModel::OnRuntimeModeChanged_Implementation(
	EMMOClientRuntimeMode OldMode, EMMOClientRuntimeMode NewMode)
{
	(void)OldMode;
	(void)NewMode;
}

void UMMOClientViewModel::HandleSessionChanged(
	EMMOClientSessionPhase OldPhase, const FMMOClientSessionContext& Context)
{
	OnSessionChanged(OldPhase, Context);
}

void UMMOClientViewModel::HandleSessionContextChanged(
	const FMMOClientSessionContext& OldContext,
	const FMMOClientSessionContext& NewContext)
{
	OnSessionContextChanged(OldContext, NewContext);
	OnChanged.Broadcast();
}

void UMMOClientViewModel::HandleOperationChanged(
	const FMMOClientOperation& Operation)
{
	if (!FeatureId.IsNone() && Operation.FeatureId != FeatureId) return;
	OnTrackedOperationChanged(Operation);
	OnChanged.Broadcast();
}

void UMMOClientViewModel::HandleRuntimeModeChanged(
	EMMOClientRuntimeMode OldMode, EMMOClientRuntimeMode NewMode)
{
	OnRuntimeModeChanged(OldMode, NewMode);
	OnChanged.Broadcast();
}
