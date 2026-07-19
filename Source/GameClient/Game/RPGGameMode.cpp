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
	SpawnLocalPreviewActors();
}

void ARPGGameMode::SpawnLocalPreviewActors()
{
	UWorld* World = GetWorld();
	if (!World || GetNetMode() != NM_Standalone) return;

	bool bHasNPC = false;
	for (TActorIterator<ANPCCharacter> It(World); It; ++It)
	{
		bHasNPC = true;
		break;
	}

	TSet<FString> ExistingMonsterIds;
	for (TActorIterator<AMonsterCharacter> It(World); It; ++It)
	{
		ExistingMonsterIds.Add(It->GetTargetConfigId_Implementation());
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlayerPawn) return;
	const FVector Forward = PlayerPawn->GetActorForwardVector();
	const FVector Right = PlayerPawn->GetActorRightVector();
	const FVector Origin = PlayerPawn->GetActorLocation();

	if (!bHasNPC)
	{
		const FVector NpcLocation = Origin + Forward * 450.0f + Right * 120.0f
			+ FVector(0.0f, 0.0f, 80.0f);
		World->SpawnActor<ANPCCharacter>(ANPCCharacter::StaticClass(), NpcLocation,
			(Origin - NpcLocation).Rotation());
	}

	const auto SpawnMonsterIfMissing = [World, Origin, Forward, Right, &ExistingMonsterIds](
		const FString& MonsterId, const float ForwardOffset,
		const float RightOffset, const float HeightOffset)
	{
		if (ExistingMonsterIds.Contains(MonsterId)) return;
		const FVector SpawnLocation = Origin + Forward * ForwardOffset
			+ Right * RightOffset + FVector(0.0f, 0.0f, HeightOffset);
		if (AMonsterCharacter* Monster = World->SpawnActor<AMonsterCharacter>(
			AMonsterCharacter::StaticClass(), SpawnLocation,
			(Origin - SpawnLocation).Rotation()))
		{
			Monster->SetMonsterId(MonsterId);
			ExistingMonsterIds.Add(MonsterId);
		}
	};

	// Preserve the original quest loop, then add the imported preview monsters.
	SpawnMonsterIfMissing(TEXT("monster_wolf_001"), 850.0f, -160.0f, 80.0f);
	SpawnMonsterIfMissing(TEXT("monster_skeleton_001"), 650.0f, -420.0f, 60.0f);
	SpawnMonsterIfMissing(TEXT("monster_slime_001"), 760.0f, 320.0f, 40.0f);
}
