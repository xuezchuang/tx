#pragma once

#include "CoreMinimal.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "UObject/Object.h"
#include "MMOClientBusinessSettings.generated.h"

class UMMOClientFeature;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "MMO Client Business"))
class GAMECLIENT_API UMMOClientBusinessSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category = "MMO|Business")
	EMMOClientRuntimeMode DefaultRuntimeMode = EMMOClientRuntimeMode::Online;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Business", meta = (ClampMin = "0.1", ClampMax = "300.0"))
	float DefaultOperationTimeoutSeconds = 15.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Business", meta = (ClampMin = "16", ClampMax = "4096"))
	int32 MaximumOperationHistory = 256;

	// Optional project-specific feature objects. Built-in projections are
	// registered natively; later business slices can be added without editing
	// the runtime coordinator. Blueprint classes are soft references and must
	// be included by a Primary Asset Label or the project's cook settings.
	UPROPERTY(Config, EditAnywhere, Category = "MMO|Business")
	TArray<TSoftClassPtr<UMMOClientFeature>> FeatureClasses;
};
