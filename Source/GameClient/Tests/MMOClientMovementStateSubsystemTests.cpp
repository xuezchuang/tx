#include "MMO/MMOClientMovementStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientMovementStateTest,
	"GameClient.MMO.Movement.PredictionCorrectionInterpolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientMovementStateTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	GameInstance->AddToRoot();
	GameInstance->Init();
	UMMOClientStateSubsystem* ClientState = GameInstance->GetSubsystem<UMMOClientStateSubsystem>();
	UMMOClientMovementStateSubsystem* Movement =
		GameInstance->GetSubsystem<UMMOClientMovementStateSubsystem>();
	if (!TestNotNull(TEXT("Client state exists"), ClientState)
		|| !TestNotNull(TEXT("Movement state exists"), Movement))
	{
		GameInstance->Shutdown();
		GameInstance->RemoveFromRoot();
		return false;
	}

	mmo::CharacterBootstrapSnapshot BootstrapSnapshot;
	BootstrapSnapshot.account_id = mmo::AccountId{1001};
	BootstrapSnapshot.character_id = mmo::CharacterId{2001};
	BootstrapSnapshot.entity_id = mmo::EntityId{3001};
	BootstrapSnapshot.character_name = "Mover";
	BootstrapSnapshot.level = 20;
	BootstrapSnapshot.character_revision = 1;
	BootstrapSnapshot.item_registry.account_id = BootstrapSnapshot.account_id;
	BootstrapSnapshot.item_registry.revision = 1;
	BootstrapSnapshot.inventory.character_id = BootstrapSnapshot.character_id;
	BootstrapSnapshot.inventory.revision = 1;
	BootstrapSnapshot.equipment.character_id = BootstrapSnapshot.character_id;
	BootstrapSnapshot.equipment.revision = 1;
	mmo::CharacterBootstrapResult Bootstrap;
	Bootstrap.code = mmo::ResultCode::Success;
	Bootstrap.snapshot = MoveTemp(BootstrapSnapshot);
	FString Error;
	TestTrue(TEXT("Character fixture applies"),
		ClientState->ApplyCharacterBootstrap(Bootstrap, Error));

	FMMOClientMovementInputSample Input;
	Input.EntityId = 3001;
	Input.ClientSequence = 1;
	Input.ClientTimestampMs = 1'000;
	Input.Location = FVector::ZeroVector;
	Input.Rotation = FRotator::ZeroRotator;
	Input.Velocity = FVector(100.0, 0.0, 0.0);
	Input.InputDirection = FVector::ForwardVector;
	TestTrue(TEXT("Local input sample applies"), Movement->RecordLocalInput(Input, Error));
	TestFalse(TEXT("Duplicate local input sequence is rejected"),
		Movement->RecordLocalInput(Input, Error));

	FMMOClientMovementSnapshot Server;
	Server.EntityId = 3001;
	Server.ServerSequence = 1;
	Server.AcknowledgedClientSequence = 1;
	Server.ServerTimestampMs = 1'100;
	Server.Location = FVector(100.0, 0.0, 0.0);
	Server.Velocity = FVector(100.0, 0.0, 0.0);
	Server.Revision = 1;
	TestTrue(TEXT("Local server acknowledgement applies"),
		Movement->ApplyServerSnapshot(Server, Error));
	TestEqual(TEXT("Acknowledged input is removed"),
		Movement->GetPendingLocalInputs().Num(), 0);
	TestEqual(TEXT("Acknowledged sequence is retained"),
		Movement->GetLastAcknowledgedClientSequence(), static_cast<int64>(1));
	TestFalse(TEXT("Small position error produces soft correction"),
		Movement->GetLastLocalCorrection().bHardCorrection);

	Input.ClientSequence = 2;
	Input.ClientTimestampMs = 1'200;
	Input.Location = FVector(1000.0, 0.0, 0.0);
	TestTrue(TEXT("Second local input applies"), Movement->RecordLocalInput(Input, Error));
	Server.ServerSequence = 2;
	Server.AcknowledgedClientSequence = 2;
	Server.ServerTimestampMs = 1'300;
	Server.Location = FVector(2000.0, 0.0, 0.0);
	Server.Revision = 2;
	TestTrue(TEXT("Large correction snapshot applies"),
		Movement->ApplyServerSnapshot(Server, Error));
	TestTrue(TEXT("Large position error produces hard correction"),
		Movement->GetLastLocalCorrection().bHardCorrection);

	FMMOClientMovementSnapshot InvalidAck = Server;
	InvalidAck.ServerSequence = 3;
	InvalidAck.AcknowledgedClientSequence = 3;
	InvalidAck.Revision = 3;
	TestFalse(TEXT("Acknowledgement beyond sent sequence is rejected"),
		Movement->ApplyServerSnapshot(InvalidAck, Error));

	FMMOClientMovementSnapshot Remote;
	Remote.EntityId = 4001;
	Remote.ServerSequence = 1;
	Remote.ServerTimestampMs = 1'000;
	Remote.Location = FVector::ZeroVector;
	Remote.Velocity = FVector(100.0, 0.0, 0.0);
	Remote.Revision = 1;
	TestTrue(TEXT("First remote snapshot applies"), Movement->ApplyServerSnapshot(Remote, Error));
	Remote.ServerSequence = 2;
	Remote.ServerTimestampMs = 2'000;
	Remote.Location = FVector(100.0, 0.0, 0.0);
	Remote.Revision = 2;
	TestTrue(TEXT("Second remote snapshot applies"), Movement->ApplyServerSnapshot(Remote, Error));
	FMMOClientMovementSnapshot Sampled;
	TestTrue(TEXT("Remote interpolation succeeds"),
		Movement->SampleRemoteEntityAtServerTime(4001, 1'500, Sampled));
	TestEqual(TEXT("Remote interpolation is halfway"), Sampled.Location.X, 50.0);
	TestTrue(TEXT("Remote short extrapolation succeeds"),
		Movement->SampleRemoteEntityAtServerTime(4001, 2'500, Sampled));
	TestEqual(TEXT("Remote extrapolation is capped at 250ms"), Sampled.Location.X, 125.0);

	GameInstance->Shutdown();
	GameInstance->RemoveFromRoot();
	return true;
}

#endif
