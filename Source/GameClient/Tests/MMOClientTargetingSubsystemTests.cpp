#include "MMO/MMOClientTargetingSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientTargetingTest,
	"GameClient.MMO.Targeting.SelectionAndInvalidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientTargetingTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	GameInstance->AddToRoot();
	GameInstance->Init();
	UMMOCombatStateSubsystem* CombatState = GameInstance->GetSubsystem<UMMOCombatStateSubsystem>();
	UMMOWorldInteractionStateSubsystem* WorldState =
		GameInstance->GetSubsystem<UMMOWorldInteractionStateSubsystem>();
	UMMOClientTargetingSubsystem* Targeting =
		GameInstance->GetSubsystem<UMMOClientTargetingSubsystem>();
	if (!TestNotNull(TEXT("Combat state exists"), CombatState)
		|| !TestNotNull(TEXT("World state exists"), WorldState)
		|| !TestNotNull(TEXT("Targeting subsystem exists"), Targeting))
	{
		GameInstance->Shutdown();
		GameInstance->RemoveFromRoot();
		return false;
	}

	auto MakeMonster = [](const std::uint64_t EntityId, const FVector& Location)
	{
		mmo::MonsterInstanceState Monster;
		Monster.entity_id = mmo::EntityId{EntityId};
		Monster.definition_id = mmo::MonsterId{401};
		Monster.spawn_id = mmo::SpawnId{301};
		Monster.level = 10;
		Monster.life_state = mmo::MonsterLifeState::Alive;
		Monster.world_position.transform.position_centimeters = {
			Location.X, Location.Y, Location.Z};
		Monster.resources.push_back({mmo::ResourceType::Health, 100.0, 100.0, 0.0});
		Monster.revision = 1;
		return Monster;
	};

	FString Error;
	mmo::MonsterInstanceState FrontMonster = MakeMonster(5001, FVector(1000.0, 0.0, 0.0));
	mmo::MonsterInstanceState OffsetMonster = MakeMonster(5002, FVector(500.0, 300.0, 0.0));
	TestTrue(TEXT("Front monster applies"), CombatState->ApplyMonsterSnapshot(FrontMonster, Error));
	TestTrue(TEXT("Offset monster applies"), CombatState->ApplyMonsterSnapshot(OffsetMonster, Error));
	TestTrue(TEXT("Best aimed monster is selected"), Targeting->SelectBestMonster(
		FVector::ZeroVector, FVector::ForwardVector, 3000.0f, 0.35f, Error));
	TestEqual(TEXT("Straight-ahead monster wins target score"),
		Targeting->GetCurrentTarget().Entity.EntityId, static_cast<int64>(5001));
	FMMOClientTargetSpec TargetSpec;
	TestTrue(TEXT("Current selection builds a skill entity target"),
		Targeting->BuildCurrentEntityTargetSpec(TargetSpec));
	TestEqual(TEXT("Skill target retains selected entity"),
		TargetSpec.Entity.EntityId, static_cast<int64>(5001));

	FrontMonster.life_state = mmo::MonsterLifeState::Dead;
	FrontMonster.revision = 2;
	FrontMonster.died_at_ms = 2'000;
	TestTrue(TEXT("Dead monster snapshot applies"),
		CombatState->ApplyMonsterSnapshot(FrontMonster, Error));
	TestFalse(TEXT("Target clears when selected monster dies"), Targeting->HasCurrentTarget());

	mmo::NpcInstanceState Npc;
	Npc.entity_id = mmo::EntityId{6001};
	Npc.definition_id = mmo::NpcId{501};
	Npc.world_position.transform.position_centimeters = {100.0, 0.0, 0.0};
	Npc.interaction_enabled = true;
	Npc.revision = 1;
	TestTrue(TEXT("NPC snapshot applies"), WorldState->ApplyNpcSnapshot(Npc, Error));
	FMMOClientEntityRef NpcRef;
	NpcRef.EntityId = 6001;
	NpcRef.Kind = EMMOClientEntityKind::Npc;
	TestTrue(TEXT("Known NPC can be explicitly selected"),
		Targeting->SelectEntity(NpcRef, FVector::ZeroVector, Error));
	TestEqual(TEXT("NPC target is neutral"), Targeting->GetCurrentTarget().Disposition,
		EMMOClientTargetDisposition::Neutral);
	TestEqual(TEXT("NPC target distance is projected"),
		Targeting->GetCurrentTarget().Distance, 100.0f);

	GameInstance->Shutdown();
	GameInstance->RemoveFromRoot();
	return true;
}

#endif
