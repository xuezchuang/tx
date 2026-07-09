#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "RPGTypes.h"
#include "RPGSaveGame.generated.h"

UCLASS()
class GAMECORE_API URPGSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RPG|Save")
	FPlayerSaveData PlayerData;
};
