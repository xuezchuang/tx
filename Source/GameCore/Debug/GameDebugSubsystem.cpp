#include "Debug/GameDebugSubsystem.h"

#include "Attributes/AttributeComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Monster/MonsterCharacter.h"
#include "Quest/QuestComponent.h"
#include "Save/SaveGameManager.h"
#include "Skill/SkillComponent.h"
#include "TimerManager.h"
#include "UnrealClient.h"

void UGameDebugSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	RegisterCommands();
}

void UGameDebugSubsystem::Deinitialize()
{
	UnregisterCommands();
	Super::Deinitialize();
}

void UGameDebugSubsystem::RegisterCommands()
{
	IConsoleManager& ConsoleManager = IConsoleManager::Get();
	if (ConsoleManager.FindConsoleObject(TEXT("rpg.AddExp")))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[RPG] Debug console commands are already registered."));
		return;
	}

	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.AddExp"), TEXT("Usage: rpg.AddExp 100"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleAddExp)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.AddItem"), TEXT("Usage: rpg.AddItem item_potion_small 3"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleAddItem)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.SpawnMonster"), TEXT("Usage: rpg.SpawnMonster monster_wolf_001"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleSpawnMonster)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.CastSkill"), TEXT("Usage: rpg.CastSkill skill_tianhui_xuanyan"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleCastSkill)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.CaptureHud"), TEXT("Capture the game viewport with UI after one second"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleCaptureHud)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.Teleport"), TEXT("Usage: rpg.Teleport X Y Z"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleTeleport)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.PrintAttributes"), TEXT("Print player attributes"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandlePrintAttributes)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.Save"), TEXT("Save local player data"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleSave)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.Load"), TEXT("Load local player data"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleLoad)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.ReloadConfig"), TEXT("Reload Config/GameData JSON files"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleReloadConfig)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.ClearSave"), TEXT("Delete local save slot"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandleClearSave)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.PrintQuests"), TEXT("Print player quest state"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandlePrintQuests)));
	RegisteredCommands.Add(ConsoleManager.RegisterConsoleCommand(TEXT("rpg.PrintMonsterState"), TEXT("Print the nearest monster state"), FConsoleCommandWithWorldAndArgsDelegate::CreateUObject(this, &UGameDebugSubsystem::HandlePrintMonsterState)));
}

void UGameDebugSubsystem::UnregisterCommands()
{
	IConsoleManager& ConsoleManager = IConsoleManager::Get();
	for (IConsoleObject* Command : RegisteredCommands)
	{
		if (Command)
		{
			ConsoleManager.UnregisterConsoleObject(Command, false);
		}
	}
	RegisteredCommands.Reset();
}

void UGameDebugSubsystem::HandleAddExp(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	UAttributeComponent* Attributes = Player ? Player->FindComponentByClass<UAttributeComponent>() : nullptr;
	if (Attributes && Args.Num() > 0)
	{
		Attributes->AddExperience(FCString::Atoi(*Args[0]));
	}
}

void UGameDebugSubsystem::HandleAddItem(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	UInventoryComponent* Inventory = Player ? Player->FindComponentByClass<UInventoryComponent>() : nullptr;
	if (Inventory && Args.Num() > 0)
	{
		const int32 Count = Args.Num() > 1 ? FMath::Max(1, FCString::Atoi(*Args[1])) : 1;
		Inventory->AddItem(Args[0], Count);
	}
}

void UGameDebugSubsystem::HandleSpawnMonster(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	if (!Player || !World)
	{
		return;
	}

	const FVector SpawnLocation = Player->GetActorLocation() + Player->GetActorForwardVector() * 300.0f + FVector(0.0f, 0.0f, 60.0f);
	const FRotator SpawnRotation = Player->GetActorRotation();
	AMonsterCharacter* Monster = World->SpawnActor<AMonsterCharacter>(AMonsterCharacter::StaticClass(), SpawnLocation, SpawnRotation);
	if (Monster && Args.Num() > 0)
	{
		Monster->SetMonsterId(Args[0]);
	}
}

void UGameDebugSubsystem::HandleCastSkill(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	USkillComponent* Skills = Player ? Player->FindComponentByClass<USkillComponent>() : nullptr;
	if (!Skills) return;
	const FString SkillId = Args.IsEmpty() ? TEXT("skill_tianhui_xuanyan") : Args[0];
	const bool bCast = Skills->TryCastSkill(SkillId);
	UE_LOG(LogTemp, Log, TEXT("[RPG] rpg.CastSkill id=%s result=%d cooldown=%.2f"),
		*SkillId, bCast ? 1 : 0, Skills->GetCooldownRemaining(SkillId));
}

void UGameDebugSubsystem::HandleCaptureHud(const TArray<FString>& Args, UWorld* World)
{
	if (!World) return;
	FTimerHandle CaptureTimer;
	World->GetTimerManager().SetTimer(
		CaptureTimer,
		FTimerDelegate::CreateLambda([]
			{
				FScreenshotRequest::RequestScreenshot(true, true);
			}),
		1.0f,
		false);
	UE_LOG(LogTemp, Log, TEXT("[RPG] HUD screenshot scheduled"));
}

void UGameDebugSubsystem::HandleTeleport(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	if (!Player || Args.Num() < 3)
	{
		return;
	}

	Player->SetActorLocation(FVector(FCString::Atof(*Args[0]), FCString::Atof(*Args[1]), FCString::Atof(*Args[2])));
}

void UGameDebugSubsystem::HandlePrintAttributes(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	const UAttributeComponent* Attributes = Player ? Player->FindComponentByClass<UAttributeComponent>() : nullptr;
	if (!Attributes)
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("[RPG] Attr level=%d exp=%d hp=%.1f/%.1f mp=%.1f/%.1f stamina=%.1f/%.1f atk=%.1f def=%.1f speed=%.1f"),
		Attributes->GetLevel(),
		Attributes->GetExperience(),
		Attributes->GetCurrentHealth(),
		Attributes->GetMaxHealthValue(),
		Attributes->GetCurrentMana(),
		Attributes->GetMaxManaValue(),
		Attributes->GetCurrentStamina(),
		Attributes->GetMaxStaminaValue(),
		Attributes->GetAttackPower(),
		Attributes->GetDefensePower(),
		Attributes->GetMoveSpeedValue());
}

void UGameDebugSubsystem::HandleSave(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	if (Player && World && World->GetGameInstance())
	{
		if (USaveGameManager* SaveManager = World->GetGameInstance()->GetSubsystem<USaveGameManager>())
		{
			const bool bSaved = SaveManager->SavePlayer(Player);
			UE_LOG(LogTemp, Log, TEXT("[RPG] rpg.Save result=%d"), bSaved ? 1 : 0);
		}
	}
}

void UGameDebugSubsystem::HandleLoad(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	if (Player && World && World->GetGameInstance())
	{
		if (USaveGameManager* SaveManager = World->GetGameInstance()->GetSubsystem<USaveGameManager>())
		{
			const bool bLoaded = SaveManager->LoadPlayer(Player);
			UE_LOG(LogTemp, Log, TEXT("[RPG] rpg.Load result=%d"), bLoaded ? 1 : 0);
		}
	}
}

void UGameDebugSubsystem::HandleReloadConfig(const TArray<FString>& Args, UWorld* World)
{
	if (World && World->GetGameInstance())
	{
		if (UConfigManager* ConfigManager = World->GetGameInstance()->GetSubsystem<UConfigManager>())
		{
			ConfigManager->ReloadConfigs();
		}
	}
}

void UGameDebugSubsystem::HandleClearSave(const TArray<FString>& Args, UWorld* World)
{
	if (World && World->GetGameInstance())
	{
		if (USaveGameManager* SaveManager = World->GetGameInstance()->GetSubsystem<USaveGameManager>())
		{
			SaveManager->DeleteSave();
		}
	}
}

void UGameDebugSubsystem::HandlePrintQuests(const TArray<FString>& Args, UWorld* World)
{
	AActor* Player = GetPlayerActor(World);
	const UQuestComponent* Quest = Player ? Player->FindComponentByClass<UQuestComponent>() : nullptr;
	if (!Quest)
	{
		return;
	}

	for (const FQuestProgressSave& Progress : Quest->GetQuestProgressArray())
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Quest %s state=%d progress=%d"), *Progress.QuestId, static_cast<int32>(Progress.State), Progress.CurrentCount);
	}
}

void UGameDebugSubsystem::HandlePrintMonsterState(const TArray<FString>& Args, UWorld* World)
{
	if (!World)
	{
		return;
	}

	AActor* Player = GetPlayerActor(World);
	float BestDistanceSq = TNumericLimits<float>::Max();
	AMonsterCharacter* BestMonster = nullptr;

	for (TActorIterator<AMonsterCharacter> It(World); It; ++It)
	{
		const float DistanceSq = Player ? FVector::DistSquared(Player->GetActorLocation(), It->GetActorLocation()) : 0.0f;
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			BestMonster = *It;
		}
	}

	if (BestMonster)
	{
		const UAttributeComponent* Attributes = BestMonster->GetAttributeComponent();
		UE_LOG(LogTemp, Log, TEXT("[RPG] Nearest monster=%s id=%s state=%d hp=%.1f/%.1f"),
			*GetNameSafe(BestMonster),
			*IGameplayTargetInterface::Execute_GetTargetConfigId(BestMonster),
			static_cast<int32>(BestMonster->GetAIState()),
			Attributes ? Attributes->GetCurrentHealth() : 0.0f,
			Attributes ? Attributes->GetMaxHealthValue() : 0.0f);
	}
}

AActor* UGameDebugSubsystem::GetPlayerActor(UWorld* World) const
{
	return World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
}
