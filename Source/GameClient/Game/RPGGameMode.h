#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RPGGameMode.generated.h"

UCLASS()
class GAMECLIENT_API ARPGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARPGGameMode();

protected:
	virtual void BeginPlay() override;

private:
	void SpawnLocalPreviewActors();
};
