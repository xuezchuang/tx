#pragma once

#include "CoreMinimal.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "StructUtils/InstancedStruct.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOClientEventRouterSubsystem.generated.h"

class UMMOClientBusinessSubsystem;

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientEventEnvelope
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Event")
	FName FeatureId;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Event")
	FName EventType;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Event")
	int64 SessionEpoch = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Event")
	int64 Sequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Event")
	int64 AggregateId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Event")
	int64 Revision = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Event")
	FInstancedStruct Payload;
};

DECLARE_DELEGATE_RetVal_TwoParams(
	EMMOClientApplyResult,
	FMMOClientEventReducer,
	const FMMOClientEventEnvelope&,
	FMMOClientError&);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOClientStateChangeSignature,
	const FMMOClientStateChange&, Change);

// Routes decoded business events to one registered reducer. Transport and
// standalone simulation both publish the same envelope, so stores and UI do
// not care where an event originated.
UCLASS()
class GAMECLIENT_API UMMOClientEventRouterSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Event")
	FOnMMOClientStateChangeSignature OnStateChange;

	bool RegisterReducer(
		FName FeatureId,
		FName EventType,
		const UScriptStruct* ExpectedPayloadType,
		UObject* Owner,
		const FMMOClientEventReducer& Reducer,
		FString& OutError,
		bool bAllowWhenDegraded = false);

	bool UnregisterReducer(FName EventType, UObject* Owner);
	void UnregisterReducers(UObject* Owner);

	bool RouteEvent(
		const FMMOClientEventEnvelope& Envelope,
		FMMOClientError& OutError,
		EMMOClientApplyResult& OutResult);

	UFUNCTION(BlueprintPure, Category = "MMO|Event")
	bool HasReducer(FName EventType) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Event")
	TArray<FName> GetRegisteredEventTypes() const;

private:
	struct FReducerEntry
	{
		FName FeatureId;
		TWeakObjectPtr<const UScriptStruct> ExpectedPayloadType;
		TWeakObjectPtr<UObject> Owner;
		FMMOClientEventReducer Reducer;
		bool bAllowWhenDegraded = false;
	};

	TMap<FName, FReducerEntry> Reducers;
	TWeakObjectPtr<UMMOClientBusinessSubsystem> BusinessSubsystem;
};
