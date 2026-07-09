#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "RPGTypes.h"
#include "GameplayTargetInterface.generated.h"

UINTERFACE(BlueprintType)
class GAMECORE_API UGameplayTargetInterface : public UInterface
{
	GENERATED_BODY()
};

class GAMECORE_API IGameplayTargetInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "RPG|Target")
	FString GetTargetConfigId() const;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "RPG|Target")
	ECombatFaction GetCombatFaction() const;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "RPG|Target")
	void HandleKilledBy(AActor* Killer);
};
