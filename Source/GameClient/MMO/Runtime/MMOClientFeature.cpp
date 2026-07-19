#include "MMO/Runtime/MMOClientFeature.h"

#include "MMO/Runtime/MMOClientBusinessSubsystem.h"

bool UMMOClientFeature::ActivateInternal(
	UMMOClientBusinessSubsystem* InRuntime, FString& OutError)
{
	if (bActive || !IsValid(InRuntime) || FeatureId.IsNone())
	{
		OutError = TEXT("feature_activation_invalid");
		return false;
	}

	Runtime = InRuntime;
	if (!OnActivateFeature(InRuntime, OutError))
	{
		// Activation is transactional: give the feature a chance to unregister
		// any handlers/reducers it installed before returning failure.
		OnDeactivateFeature();
		Runtime.Reset();
		return false;
	}
	bActive = true;
	return true;
}

void UMMOClientFeature::DeactivateInternal()
{
	if (!bActive) return;
	OnDeactivateFeature();
	bActive = false;
	Runtime.Reset();
}

void UMMOClientFeature::ResetInternal(EMMOClientResetReason Reason)
{
	if (bActive) OnResetFeature(Reason);
}

bool UMMOClientFeature::OnActivateFeature_Implementation(
	UMMOClientBusinessSubsystem* InRuntime, FString& OutError)
{
	(void)InRuntime;
	OutError.Reset();
	return true;
}

void UMMOClientFeature::OnDeactivateFeature_Implementation()
{
}

void UMMOClientFeature::OnResetFeature_Implementation(EMMOClientResetReason Reason)
{
	(void)Reason;
}
