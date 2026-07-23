#include "Config/ConfigManager.h"
#include "Attributes/AttributeComponent.h"
#include "Skill/SkillComponent.h"

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FYijianSkillCatalogValidationTest,
	"GameCore.Skill.YijianCatalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FYijianSkillCatalogValidationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UConfigManager* Config = NewObject<UConfigManager>(GameInstance);
	TestNotNull(TEXT("Config manager is created"), Config);
	if (!Config) return false;
	TestTrue(TEXT("All game configs including Yijian catalog load"), Config->LoadAllConfigs());
	const TArray<FYijianSkillDefinition>& Skills = Config->GetYijianSkillCatalog();
	TestEqual(TEXT("Yijian has exactly 21 skills"), Skills.Num(), 21);
	TestEqual(TEXT("Tianhui school has seven skills"),
		Config->GetYijianSkillsBySchool(TEXT("TianhuiYunwujian")).Num(), 7);
	TestEqual(TEXT("Yujian school has seven skills"),
		Config->GetYijianSkillsBySchool(TEXT("Yujianshu")).Num(), 7);
	TestEqual(TEXT("Xianxin school has seven skills"),
		Config->GetYijianSkillsBySchool(TEXT("XianxinYijianjue")).Num(), 7);

	int32 ActiveCount = 0;
	int32 PassiveCount = 0;
	int32 PreviewLevelCount = 0;
	TSet<int64> NumericIds;
	TSet<FString> Codes;
	for (const FYijianSkillDefinition& Skill : Skills)
	{
		NumericIds.Add(Skill.NumericSkillId);
		Codes.Add(Skill.SkillId);
		PassiveCount += Skill.IsPassive() ? 1 : 0;
		ActiveCount += Skill.IsPassive() ? 0 : 1;
		PreviewLevelCount += Skill.ReferenceLevelConfirmed ? 0 : 1;
		TestEqual(*FString::Printf(TEXT("%s learning rules remain explicit unknown data"),
			*Skill.SkillId), Skill.LearningRulesEvidence, FString(TEXT("Unknown")));
		TestEqual(*FString::Printf(TEXT("%s has no fabricated maximum level"),
			*Skill.SkillId), Skill.MaximumLevel, 0);
		TestTrue(*FString::Printf(TEXT("%s has no fabricated learning rows"),
			*Skill.SkillId), Skill.LearningRules.IsEmpty());
		const FYijianSkillLevelConfig* Level = Skill.GetReferenceLevelDefinition();
		TestNotNull(*FString::Printf(TEXT("%s has a runtime reference level"), *Skill.SkillId), Level);
		if (Level)
		{
			TestFalse(*FString::Printf(TEXT("%s damage tuning is not final"), *Skill.SkillId),
				Level->DamageValuesFinal);
			if (!Skill.IsPassive())
			{
				TestTrue(*FString::Printf(TEXT("%s has global recovery"), *Skill.SkillId),
					Level->GlobalCooldownMs > 0);
			}
		}
		TestNotNull(TEXT("Numeric id maps back to a skill"),
			Config->GetYijianSkillConfigByNumericId(Skill.NumericSkillId));
	}
	TestEqual(TEXT("Numeric ids are unique"), NumericIds.Num(), 21);
	TestEqual(TEXT("String ids are unique"), Codes.Num(), 21);
	TestEqual(TEXT("There are 18 active skills"), ActiveCount, 18);
	TestEqual(TEXT("There are three passives"), PassiveCount, 3);
	TestEqual(TEXT("Six source levels remain unconfirmed"), PreviewLevelCount, 6);
	TestEqual(TEXT("Yijian range-unit scale uses the exact temporary contract value"),
		Config->GetYijianRangeUnitCentimeters(), 100.0);
	TestFalse(TEXT("Source-game range conversion remains explicitly unconfirmed"),
		Config->IsYijianRangeUnitScaleConfirmed());
	TestFalse(TEXT("Learning and upgrade rules remain explicitly unconfirmed"),
		Config->AreYijianLearningRulesConfirmed());
	TestTrue(TEXT("Yijian catalog fingerprint is stable and non-zero"),
		Config->GetYijianSkillCatalogFingerprint() > 0);
	TestEqual(TEXT("Yijian catalog manifest version is verified"),
		Config->GetYijianSkillCatalogVersion(), 3);
	const TArray<FYijianSkillDefinition> CoreLoopSkills = Skills.FilterByPredicate(
		[](const FYijianSkillDefinition& Skill)
		{
			return Skill.ImplementationState == TEXT("CoreLoop");
		});
	TestEqual(TEXT("Exactly one skill is enabled for the phase-one core loop"),
		CoreLoopSkills.Num(), 1);
	if (CoreLoopSkills.Num() == 1)
	{
		TestEqual(TEXT("Shang Shan Ruo Shui is the phase-one sample"),
			CoreLoopSkills[0].NumericSkillId, static_cast<int64>(11102));
		TestTrue(TEXT("The phase-one sample level is source-confirmed"),
			CoreLoopSkills[0].ReferenceLevelConfirmed);
		const FYijianSkillLevelConfig* SampleLevel =
			CoreLoopSkills[0].GetReferenceLevelDefinition();
		TestNotNull(TEXT("The lifecycle sample has a reference row"), SampleLevel);
		if (SampleLevel)
		{
			TestEqual(TEXT("The zero skill-energy value is marked unknown, not confirmed"),
				SampleLevel->SkillEnergyCostEvidence, FString(TEXT("Unknown")));
		}
		TestEqual(TEXT("The lifecycle sample weapon requirement is explicitly unknown"),
			CoreLoopSkills[0].RequiredWeaponEvidence, FString(TEXT("Unknown")));
	}
	const TArray<FYijianSkillDefinition> FullyExecutableSkills = Skills.FilterByPredicate(
		[](const FYijianSkillDefinition& Skill)
		{
			return Skill.IsRuntimeFullyExecutable();
		});
	TestEqual(TEXT("No current skill is falsely marked fully executable"),
		FullyExecutableSkills.Num(), 0);
	const FYijianStatusDefinition* Rooted =
		Config->GetYijianStatusConfig(TEXT("status_yijian_rooted"));
	TestNotNull(TEXT("Rooted status is configured"), Rooted);
	if (Rooted)
	{
		TestEqual(TEXT("Rooted has a stable numeric protocol id"),
			Rooted->NumericStatusId, static_cast<int64>(21016));
		TestTrue(TEXT("Numeric status lookup resolves the same status"),
			Config->GetYijianStatusConfigByNumericId(21016) == Rooted);
		TestTrue(TEXT("Rooted can break when damage is taken"), Rooted->RemovesOnDamage);
		TestEqual(TEXT("Rooted has the screenshot-confirmed 50% damage break chance"),
			Rooted->RemoveOnDamageChance, 0.5);
	}
	const FYijianStatusDefinition* ShenZiZai =
		Config->GetYijianStatusConfig(TEXT("status_yijian_shenzizai"));
	TestNotNull(TEXT("Shen Zi Zai status is configured"), ShenZiZai);
	if (ShenZiZai)
	{
		TestTrue(TEXT("Fu Jin is a structured qinggong coexistence exception"),
			ShenZiZai->ExclusiveGroupExceptions.Contains(TEXT("status_qinggong_fujin")));
	}
	const FYijianSkillDefinition* YouGui = Config->GetYijianSkillConfigByNumericId(11103);
	TestNotNull(TEXT("You Gui Yu Wu is configured"), YouGui);
	if (YouGui)
	{
		const FYijianSkillLevelConfig* Level = YouGui->GetReferenceLevelDefinition();
		const FYijianSkillEffectConfig* Dispel = Level ? Level->Effects.FindByPredicate(
			[](const FYijianSkillEffectConfig& Effect)
			{
				return Effect.EffectId == TEXT("yougui_dispel_beneficial");
			}) : nullptr;
		TestNotNull(TEXT("You Gui has its dispel descriptor"), Dispel);
		if (Dispel)
		{
			TestFalse(TEXT("Unknown high-level proc falloff is not treated as final"),
				Dispel->ProcChanceFinal);
			TestEqual(TEXT("Full-chance target threshold is structured"),
				Dispel->FullChanceTargetLevelMax, 16);
		}
	}
	const FYijianSkillDefinition* QuZeQuan = Config->GetYijianSkillConfigByNumericId(11104);
	TestNotNull(TEXT("Qu Ze Quan is configured"), QuZeQuan);
	if (QuZeQuan)
	{
		TestTrue(TEXT("Qu Ze Quan level one is confirmed by the full skill-panel reference"),
			QuZeQuan->ReferenceLevelConfirmed);
		TestEqual(TEXT("Qu Ze Quan reference level is one"), QuZeQuan->ReferenceLevel, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FYijianAuthoritativeRecoveryProjectionTest,
	"GameCore.Skill.AuthoritativeRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FYijianAuthoritativeRecoveryProjectionTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	USkillComponent* Skills = NewObject<USkillComponent>();
	TestNotNull(TEXT("Skill component is created"), Skills);
	if (!Skills) return false;
	Skills->ApplyAuthoritativeCooldownResult(11001, 15'000, 12'000, 10'000, 42);
	TestEqual(TEXT("Per-skill recovery is projected"),
		Skills->GetAuthoritativeCooldownRemaining(11001, 10'000), 5.0f);
	TestEqual(TEXT("Global recovery is projected independently"),
		Skills->GetAuthoritativeGlobalCooldownRemaining(10'000), 2.0f);
	TestTrue(TEXT("Authoritative remaining skill energy is retained"),
		Skills->HasAuthoritativeSkillEnergy());
	TestEqual(TEXT("Authoritative remaining skill energy is exact"),
		Skills->GetAuthoritativeRemainingSkillEnergy(), 42);
	Skills->ApplyAuthoritativeCooldownResult(11001, 14'000, 11'000);
	TestEqual(TEXT("Older recovery response cannot regress skill cooldown"),
		Skills->GetAuthoritativeCooldownRemaining(11001, 10'000), 5.0f);
	FMMOClientSkillBook Book;
	Book.GlobalCooldownReadyAtMs = 18'000;
	FMMOClientSkillCooldown BookCooldown;
	BookCooldown.SkillId = 11001;
	BookCooldown.AvailableCharges = 0;
	BookCooldown.MaximumCharges = 1;
	BookCooldown.ReadyAtMs = 20'000;
	Book.Cooldowns.Add(BookCooldown);
	Skills->ApplyAuthoritativeSkillBook(Book);
	TestEqual(TEXT("A newer skill-book cooldown extends the live result"),
		Skills->GetAuthoritativeCooldownRemaining(11001, 10'000), 10.0f);
	TestEqual(TEXT("A newer skill-book global recovery is merged"),
		Skills->GetAuthoritativeGlobalCooldownRemaining(10'000), 8.0f);
	Skills->ClearAuthoritativeSkillBook();
	TestEqual(TEXT("Clearing MMO state removes live skill recovery"),
		Skills->GetAuthoritativeCooldownRemaining(11001, 10'000), 0.0f);
	TestFalse(TEXT("Clearing MMO state removes projected skill energy"),
		Skills->HasAuthoritativeSkillEnergy());
	UAttributeComponent* Attributes = NewObject<UAttributeComponent>();
	Attributes->InitializeAttributes(1, 100.0f, 80.0f, 10.0f, 5.0f, 500.0f, 100.0f);
	Attributes->ApplyAuthoritativeManaCurrent(120.0f);
	TestEqual(TEXT("Authoritative skill energy corrects the visible mana pool"),
		Attributes->GetCurrentMana(), 120.0f);
	TestEqual(TEXT("Authoritative skill energy is never clamped by a stale local maximum"),
		Attributes->GetMaxManaValue(), 120.0f);
	return true;
}

#endif
