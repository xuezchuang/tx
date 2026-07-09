#include "Game/RPGGameMode.h"

#include "Character/PlayerCharacter.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/MonsterCharacter.h"
#include "NPC/NPCCharacter.h"
#include "Player/RPGPlayerController.h"
#include "UI/RPGHUD.h"

ARPGGameMode::ARPGGameMode()
{
	DefaultPawnClass = APlayerCharacter::StaticClass();
	PlayerControllerClass = ARPGPlayerController::StaticClass();
	HUDClass = ARPGHUD::StaticClass();
}

void ARPGGameMode::BeginPlay()
{
	Super::BeginPlay();
	SpawnDemoActors();
}

void ARPGGameMode::SpawnDemoActors()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	bool bHasNPC = false;
	for (TActorIterator<ANPCCharacter> It(World); It; ++It)
	{
		bHasNPC = true;
		break;
	}

	bool bHasMonster = false;
	for (TActorIterator<AMonsterCharacter> It(World); It; ++It)
	{
		bHasMonster = true;
		break;
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Origin = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	const FRotator FacingPlayer = PlayerPawn ? (PlayerPawn->GetActorLocation() - (Origin + FVector(450.0f, 120.0f, 80.0f))).Rotation() : FRotator::ZeroRotator;

	if (!bHasNPC)
	{
		World->SpawnActor<ANPCCharacter>(ANPCCharacter::StaticClass(), Origin + FVector(450.0f, 120.0f, 80.0f), FacingPlayer);
	}

	if (!bHasMonster)
	{
		World->SpawnActor<AMonsterCharacter>(AMonsterCharacter::StaticClass(), Origin + FVector(850.0f, -160.0f, 80.0f), FRotator::ZeroRotator);
	}
}
