#pragma once

#include "CoreMinimal.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "StructUtils/InstancedStruct.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOClientCommandSubsystem.generated.h"

class UMMOClientBusinessSubsystem;

USTRUCT(BlueprintType)
struct GAMECLIENT_API FMMOClientCommandEnvelope
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Command")
	int64 OperationId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Command")
	FName FeatureId;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Command")
	FName CommandType;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Command")
	int64 SessionEpoch = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Command")
	int64 CharacterId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Command")
	FInstancedStruct Payload;
};

DECLARE_DELEGATE_RetVal_TwoParams(
	EMMOClientCommandDispatchResult,
	FMMOClientCommandHandler,
	const FMMOClientCommandEnvelope&,
	FMMOClientError&);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FMMOClientCommandSubmitted,
	const FMMOClientCommandEnvelope&);

// Typed command gateway shared by online and standalone adapters. A command is
// accepted only when one handler is registered; the returned operation id then
// drives loading, completion, failure, timeout and de-duplication in UI.
UCLASS()
class GAMECLIENT_API UMMOClientCommandSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	bool RegisterCommandHandler(
		FName FeatureId,
		FName CommandType,
		const UScriptStruct* ExpectedPayloadType,
		UObject* Owner,
		const FMMOClientCommandHandler& Handler,
		FString& OutError);

	bool UnregisterCommandHandler(FName CommandType, UObject* Owner);
	void UnregisterCommandHandlers(UObject* Owner);

	int64 SubmitCommand(
		FName FeatureId,
		FName CommandType,
		const FInstancedStruct& Payload,
		const FString& CorrelationKey,
		float TimeoutSeconds,
		bool bAllowDuplicate,
		FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "MMO|Command")
	bool CompleteCommand(int64 OperationId, int64 AuthoritativeRevision = 0);

	UFUNCTION(BlueprintCallable, Category = "MMO|Command")
	bool FailCommand(int64 OperationId, const FMMOClientError& Error);

	UFUNCTION(BlueprintCallable, Category = "MMO|Command")
	bool CancelCommand(int64 OperationId, FName ReasonKey = NAME_None);

	UFUNCTION(BlueprintPure, Category = "MMO|Command")
	bool HasCommandHandler(FName CommandType) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Command")
	TArray<FName> GetRegisteredCommandTypes() const;

	FMMOClientCommandSubmitted OnCommandSubmitted;

private:
	struct FHandlerEntry
	{
		FName FeatureId;
		TWeakObjectPtr<const UScriptStruct> ExpectedPayloadType;
		TWeakObjectPtr<UObject> Owner;
		FMMOClientCommandHandler Handler;
	};

	TMap<FName, FHandlerEntry> Handlers;
	TWeakObjectPtr<UMMOClientBusinessSubsystem> BusinessSubsystem;
};
