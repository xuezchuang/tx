#include "UI/SkillActionBarRuntimePresentation.h"

FSkillActionBarRuntimePresentation FSkillActionBarRuntimePresentation::Build(
	const FSkillActionBarRuntimePresentationInput& Input)
{
	FSkillActionBarRuntimePresentation Result;
	const FMMOClientAuthoritativeSkillReadiness& Readiness = Input.Readiness;
	Result.AvailableCharges = Readiness.AvailableCharges;
	Result.MaximumCharges = Readiness.MaximumCharges;
	Result.bHasUsableResources = Input.bRuntimeStreamAvailable
		&& Readiness.bCooldownStateKnown
		&& Readiness.bSkillEnergyKnown
		&& Readiness.bHasEnoughSkillEnergy;
	Result.bHasAvailableCharge = Readiness.bHasAvailableCharge;
	Result.bCanRequestCast = Input.bRuntimeStreamAvailable
		&& Readiness.bCanRequestCast;
	Result.BlockingRemainingSeconds = FMath::Max(
		0.0f, Readiness.BlockingRemainingSeconds);

	const float ChargeBlock = Readiness.bHasAvailableCharge
		? 0.0f : Readiness.NextChargeRemainingSeconds;
	if (!Readiness.bHasAvailableCharge
		&& ChargeBlock >= FMath::Max(
			Readiness.SkillCooldownRemainingSeconds,
			Readiness.GlobalCooldownRemainingSeconds))
	{
		Result.BlockingTotalDurationSeconds =
			Input.ChargeRecoveryDurationSeconds;
	}
	else if (Readiness.GlobalCooldownRemainingSeconds
		>= Readiness.SkillCooldownRemainingSeconds)
	{
		Result.BlockingTotalDurationSeconds =
			Input.GlobalCooldownDurationSeconds;
	}
	else
	{
		Result.BlockingTotalDurationSeconds =
			Input.SkillCooldownDurationSeconds;
	}
	Result.BlockingTotalDurationSeconds = FMath::Max(
		0.0f, Result.BlockingTotalDurationSeconds);
	return Result;
}
