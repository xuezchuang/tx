#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameDebugSubsystem.generated.h"

class IConsoleObject;

UCLASS()
class GAMECORE_API UGameDebugSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	TArray<IConsoleObject*> RegisteredCommands;

	void RegisterCommands();
	void UnregisterCommands();

	void HandleAddExp(const TArray<FString>& Args, UWorld* World);
	void HandleAddItem(const TArray<FString>& Args, UWorld* World);
	void HandleSpawnMonster(const TArray<FString>& Args, UWorld* World);
	void HandleCastSkill(const TArray<FString>& Args, UWorld* World);
	void HandleCaptureHud(const TArray<FString>& Args, UWorld* World);
	void HandleTeleport(const TArray<FString>& Args, UWorld* World);
	void HandlePrintAttributes(const TArray<FString>& Args, UWorld* World);
	void HandleSave(const TArray<FString>& Args, UWorld* World);
	void HandleLoad(const TArray<FString>& Args, UWorld* World);
	void HandleReloadConfig(const TArray<FString>& Args, UWorld* World);
	void HandleClearSave(const TArray<FString>& Args, UWorld* World);
	void HandlePrintQuests(const TArray<FString>& Args, UWorld* World);
	void HandlePrintMonsterState(const TArray<FString>& Args, UWorld* World);

	AActor* GetPlayerActor(UWorld* World) const;
};
