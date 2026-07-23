#include "UI/SkillActionBarRuntimePresentation.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSkillActionBarRuntimePresentationTest,
	"GameClient.UI.ActionBar.RuntimePresentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkillActionBarRuntimePresentationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	FSkillActionBarRuntimePresentationInput Input;
	Input.bRuntimeStreamAvailable = true;
	Input.SkillCooldownDurationSeconds = 8.0f;
	Input.GlobalCooldownDurationSeconds = 1.5f;
	Input.Readiness.SkillId = 11001;
	Input.Readiness.bCooldownStateKnown = true;
	Input.Readiness.bSkillEnergyKnown = true;
	Input.Readiness.bHasEnoughSkillEnergy = true;
	Input.Readiness.bHasAvailableCharge = true;
	Input.Readiness.bCanRequestCast = true;
	Input.Readiness.AvailableCharges = 1;
	Input.Readiness.MaximumCharges = 2;

	FSkillActionBarRuntimePresentation Result =
		FSkillActionBarRuntimePresentation::Build(Input);
	TestTrue(TEXT("A ready partial-charge skill can be requested"),
		Result.bCanRequestCast);
	TestTrue(TEXT("A ready partial-charge skill has usable resources"),
		Result.bHasUsableResources);
	TestEqual(TEXT("The exact available charge count is retained"),
		Result.AvailableCharges, 1);

	Input.bRuntimeStreamAvailable = false;
	Result = FSkillActionBarRuntimePresentation::Build(Input);
	TestFalse(TEXT("An unavailable runtime stream blocks requests"),
		Result.bCanRequestCast);
	TestFalse(TEXT("An unavailable runtime stream greys the slot"),
		Result.bHasUsableResources);

	Input.bRuntimeStreamAvailable = true;
	Input.Readiness.bCanRequestCast = false;
	Input.Readiness.GlobalCooldownRemainingSeconds = 0.75f;
	Input.Readiness.BlockingRemainingSeconds = 0.75f;
	Result = FSkillActionBarRuntimePresentation::Build(Input);
	TestEqual(TEXT("Global cooldown remains an independent blocker"),
		Result.BlockingRemainingSeconds, 0.75f);
	TestEqual(TEXT("Global cooldown uses its configured presentation duration"),
		Result.BlockingTotalDurationSeconds, 1.5f);

	Input.Readiness.bHasAvailableCharge = false;
	Input.Readiness.AvailableCharges = 0;
	Input.Readiness.GlobalCooldownRemainingSeconds = 0.0f;
	Input.Readiness.NextChargeRemainingSeconds = 5.0f;
	Input.Readiness.BlockingRemainingSeconds = 5.0f;
	Result = FSkillActionBarRuntimePresentation::Build(Input);
	TestFalse(TEXT("Zero charges cannot be requested"), Result.bCanRequestCast);
	TestFalse(TEXT("Zero charges are exposed to the slot"),
		Result.bHasAvailableCharge);
	TestEqual(TEXT("The next charge is the visible blocker"),
		Result.BlockingRemainingSeconds, 5.0f);
	TestEqual(TEXT("Unknown charge recovery does not invent a mask duration"),
		Result.BlockingTotalDurationSeconds, 0.0f);
	Input.ChargeRecoveryDurationSeconds = 6.0f;
	Result = FSkillActionBarRuntimePresentation::Build(Input);
	TestEqual(TEXT("Confirmed charge recovery controls the progress duration"),
		Result.BlockingTotalDurationSeconds, 6.0f);

	Input.Readiness.bSkillEnergyKnown = false;
	Input.Readiness.bHasEnoughSkillEnergy = false;
	Result = FSkillActionBarRuntimePresentation::Build(Input);
	TestFalse(TEXT("Unknown authoritative energy greys the slot"),
		Result.bHasUsableResources);
	return true;
}

#endif
