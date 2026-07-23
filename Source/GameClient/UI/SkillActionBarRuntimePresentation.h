#pragma once

#include "CoreMinimal.h"
#include "Skill/SkillComponent.h"

struct GAMECLIENT_API FSkillActionBarRuntimePresentationInput
{
	FMMOClientAuthoritativeSkillReadiness Readiness;
	bool bRuntimeStreamAvailable = false;
	float SkillCooldownDurationSeconds = 0.0f;
	float GlobalCooldownDurationSeconds = 0.0f;
	// Zero means the authoritative/configured charge recovery duration is not
	// known yet.  The UI will show the exact countdown without inventing a
	// progress-mask ratio.
	float ChargeRecoveryDurationSeconds = 0.0f;
};

struct GAMECLIENT_API FSkillActionBarRuntimePresentation
{
	bool bHasUsableResources = false;
	bool bHasAvailableCharge = false;
	bool bCanRequestCast = false;
	float BlockingRemainingSeconds = 0.0f;
	float BlockingTotalDurationSeconds = 0.0f;
	int32 AvailableCharges = 0;
	int32 MaximumCharges = 0;

	static FSkillActionBarRuntimePresentation Build(
		const FSkillActionBarRuntimePresentationInput& Input);
};
