#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RPGTypes.h"
#include "SaveGameManager.generated.h"

UCLASS()
class GAMECORE_API USaveGameManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "RPG|Save")
	bool SavePlayer(AActor* PlayerActor);

	UFUNCTION(BlueprintCallable, Category = "RPG|Save")
	bool LoadPlayer(AActor* PlayerActor);

	UFUNCTION(BlueprintCallable, Category = "RPG|Save")
	bool DeleteSave();

	UFUNCTION(BlueprintPure, Category = "RPG|Save")
	bool HasSave() const;

	FPlayerSaveData BuildSaveData(AActor* PlayerActor) const;
	void ApplySaveData(AActor* PlayerActor, const FPlayerSaveData& SaveData) const;

private:
	UPROPERTY(EditAnywhere, Category = "RPG|Save")
	FString SaveSlotName = TEXT("RPGDemoSlot");

	UPROPERTY(EditAnywhere, Category = "RPG|Save")
	int32 UserIndex = 0;
};
