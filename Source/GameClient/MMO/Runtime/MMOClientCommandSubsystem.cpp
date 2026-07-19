#include "MMO/Runtime/MMOClientCommandSubsystem.h"

#include "MMO/Runtime/MMOClientBusinessSubsystem.h"

#include "Engine/GameInstance.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogMMOClientCommand, Log, All);

void UMMOClientCommandSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UMMOClientBusinessSubsystem>();
	BusinessSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientBusinessSubsystem>()
		: nullptr;
}

void UMMOClientCommandSubsystem::Deinitialize()
{
	Handlers.Reset();
	BusinessSubsystem.Reset();
	Super::Deinitialize();
}

bool UMMOClientCommandSubsystem::RegisterCommandHandler(
	FName FeatureId,
	FName CommandType,
	const UScriptStruct* ExpectedPayloadType,
	UObject* Owner,
	const FMMOClientCommandHandler& Handler,
	FString& OutError)
{
	OutError.Reset();
	if (FeatureId.IsNone() || CommandType.IsNone() || !IsValid(ExpectedPayloadType)
		|| !IsValid(Owner) || !Handler.IsBound())
	{
		OutError = TEXT("command_handler_registration_invalid");
		return false;
	}
	if (FHandlerEntry* Existing = Handlers.Find(CommandType))
	{
		if (Existing->Owner.IsValid() && Existing->Handler.IsBound())
		{
			OutError = TEXT("command_handler_already_registered");
			return false;
		}
		Handlers.Remove(CommandType);
	}
	if (!BusinessSubsystem.IsValid() || !BusinessSubsystem->HasFeature(FeatureId))
	{
		OutError = TEXT("command_feature_not_registered");
		return false;
	}

	FHandlerEntry Entry;
	Entry.FeatureId = FeatureId;
	Entry.ExpectedPayloadType = ExpectedPayloadType;
	Entry.Owner = Owner;
	Entry.Handler = Handler;
	Handlers.Add(CommandType, MoveTemp(Entry));
	return true;
}

bool UMMOClientCommandSubsystem::UnregisterCommandHandler(
	FName CommandType, UObject* Owner)
{
	const FHandlerEntry* Entry = Handlers.Find(CommandType);
	if (!Entry || Entry->Owner.Get() != Owner) return false;
	Handlers.Remove(CommandType);
	return true;
}

void UMMOClientCommandSubsystem::UnregisterCommandHandlers(UObject* Owner)
{
	if (!Owner) return;
	for (auto Iterator = Handlers.CreateIterator(); Iterator; ++Iterator)
	{
		if (Iterator.Value().Owner.Get() == Owner) Iterator.RemoveCurrent();
	}
}

int64 UMMOClientCommandSubsystem::SubmitCommand(
	FName FeatureId,
	FName CommandType,
	const FInstancedStruct& Payload,
	const FString& CorrelationKey,
	float TimeoutSeconds,
	bool bAllowDuplicate,
	FString& OutError)
{
	OutError.Reset();
	UMMOClientBusinessSubsystem* Business = BusinessSubsystem.Get();
	if (!Business)
	{
		OutError = TEXT("business_runtime_unavailable");
		return 0;
	}
	FHandlerEntry* Entry = Handlers.Find(CommandType);
	if (!Entry || Entry->FeatureId != FeatureId || !Entry->Owner.IsValid()
		|| !Entry->Handler.IsBound())
	{
		OutError = TEXT("command_handler_missing");
		return 0;
	}

	const UScriptStruct* ActualPayloadType = Payload.GetScriptStruct();
	const UScriptStruct* ExpectedPayloadType = Entry->ExpectedPayloadType.Get();
	if (!ActualPayloadType || !ExpectedPayloadType
		|| !ActualPayloadType->IsChildOf(ExpectedPayloadType))
	{
		OutError = TEXT("command_payload_type_invalid");
		return 0;
	}

	const int64 OperationId = Business->BeginOperation(
		FeatureId, CommandType, CorrelationKey, TimeoutSeconds,
		bAllowDuplicate, OutError);
	if (OperationId <= 0) return 0;

	FMMOClientOperation CurrentOperation;
	if (!Business->GetOperation(OperationId, CurrentOperation))
	{
		OutError = TEXT("operation_not_found_after_creation");
		return 0;
	}
	if (CurrentOperation.IsTerminal())
	{
		OutError = CurrentOperation.Error.ReasonKey.IsNone()
			? TEXT("operation_terminated_during_dispatch")
			: CurrentOperation.Error.ReasonKey.ToString();
		return 0;
	}
	if (CurrentOperation.Status != EMMOClientOperationStatus::Queued)
	{
		// De-duplication returns the active handle without dispatching twice.
		return OperationId;
	}

	FMMOClientCommandEnvelope Envelope;
	Envelope.OperationId = OperationId;
	Envelope.FeatureId = FeatureId;
	Envelope.CommandType = CommandType;
	Envelope.SessionEpoch = Business->GetSessionEpoch();
	Envelope.CharacterId = Business->GetSessionContext().CharacterId;
	Envelope.Payload = Payload;
	if (FInt64Property* OperationProperty = CastField<FInt64Property>(
		ActualPayloadType->FindPropertyByName(TEXT("ClientOperationId"))))
	{
		OperationProperty->SetPropertyValue_InContainer(
			Envelope.Payload.GetMutableMemory(), OperationId);
	}

	if (!Business->MarkOperationDispatching(OperationId)
		|| !Business->GetOperation(OperationId, CurrentOperation)
		|| CurrentOperation.IsTerminal())
	{
		OutError = CurrentOperation.Error.ReasonKey.IsNone()
			? TEXT("operation_cancelled_before_dispatch")
			: CurrentOperation.Error.ReasonKey.ToString();
		return 0;
	}

	// Operation state broadcasts are re-entrant. Re-resolve the registration
	// after them, then execute a local delegate copy so handler map mutations do
	// not invalidate memory used by this dispatch.
	Entry = Handlers.Find(CommandType);
	if (!Entry || Entry->FeatureId != FeatureId || !Entry->Owner.IsValid()
		|| !Entry->Handler.IsBound())
	{
		FMMOClientError RemovedError;
		RemovedError.Category = EMMOClientErrorCategory::Dispatch;
		RemovedError.ReasonKey = TEXT("command_handler_removed");
		RemovedError.DebugMessage = TEXT("The command handler was removed before dispatch.");
		Business->FailOperation(OperationId, RemovedError);
		OutError = RemovedError.ReasonKey.ToString();
		return 0;
	}
	const TWeakObjectPtr<UObject> HandlerOwner = Entry->Owner;
	const FMMOClientCommandHandler Handler = Entry->Handler;
	if (!HandlerOwner.IsValid() || !Handler.IsBound())
	{
		FMMOClientError RemovedError;
		RemovedError.Category = EMMOClientErrorCategory::Dispatch;
		RemovedError.ReasonKey = TEXT("command_handler_removed");
		Business->FailOperation(OperationId, RemovedError);
		OutError = RemovedError.ReasonKey.ToString();
		return 0;
	}

	FMMOClientError DispatchError;
	const EMMOClientCommandDispatchResult DispatchResult =
		Handler.Execute(Envelope, DispatchError);
	Business->GetOperation(OperationId, CurrentOperation);
	switch (DispatchResult)
	{
	case EMMOClientCommandDispatchResult::Completed:
		if (!CurrentOperation.IsTerminal())
		{
			if (!Business->CompleteOperation(OperationId))
			{
				OutError = TEXT("operation_completion_failed");
				return 0;
			}
		}
		else if (CurrentOperation.Status != EMMOClientOperationStatus::Succeeded)
		{
			OutError = CurrentOperation.Error.ReasonKey.IsNone()
				? TEXT("operation_failed_during_handler")
				: CurrentOperation.Error.ReasonKey.ToString();
			return 0;
		}
		break;

	case EMMOClientCommandDispatchResult::AwaitingServer:
		if (!CurrentOperation.IsTerminal()
			&& !Business->MarkOperationAwaitingServer(OperationId))
		{
			OutError = TEXT("operation_await_transition_failed");
			return 0;
		}
		if (Business->GetOperation(OperationId, CurrentOperation)
			&& CurrentOperation.IsTerminal()
			&& CurrentOperation.Status != EMMOClientOperationStatus::Succeeded)
		{
			OutError = CurrentOperation.Error.ReasonKey.IsNone()
				? TEXT("operation_failed_during_dispatch")
				: CurrentOperation.Error.ReasonKey.ToString();
			return 0;
		}
		break;

	case EMMOClientCommandDispatchResult::Rejected:
	default:
		if (!DispatchError.IsSet())
		{
			DispatchError.Category = EMMOClientErrorCategory::Dispatch;
			DispatchError.ReasonKey = TEXT("command_rejected");
			DispatchError.DebugMessage = TEXT("The registered command handler rejected the command.");
		}
		if (!CurrentOperation.IsTerminal())
		{
			Business->FailOperation(OperationId, DispatchError);
		}
		OutError = DispatchError.ReasonKey.ToString();
		return 0;
	}

	OnCommandSubmitted.Broadcast(Envelope);
	return OperationId;
}

bool UMMOClientCommandSubsystem::CompleteCommand(
	int64 OperationId, int64 AuthoritativeRevision)
{
	return BusinessSubsystem.IsValid()
		&& BusinessSubsystem->CompleteOperation(OperationId, AuthoritativeRevision);
}

bool UMMOClientCommandSubsystem::FailCommand(
	int64 OperationId, const FMMOClientError& Error)
{
	return BusinessSubsystem.IsValid()
		&& BusinessSubsystem->FailOperation(OperationId, Error);
}

bool UMMOClientCommandSubsystem::CancelCommand(int64 OperationId, FName ReasonKey)
{
	return BusinessSubsystem.IsValid()
		&& BusinessSubsystem->CancelOperation(OperationId, ReasonKey);
}

bool UMMOClientCommandSubsystem::HasCommandHandler(FName CommandType) const
{
	const FHandlerEntry* Entry = Handlers.Find(CommandType);
	return Entry && Entry->Owner.IsValid() && Entry->Handler.IsBound();
}

TArray<FName> UMMOClientCommandSubsystem::GetRegisteredCommandTypes() const
{
	TArray<FName> Result;
	for (const TPair<FName, FHandlerEntry>& Pair : Handlers)
	{
		if (Pair.Value.Owner.IsValid() && Pair.Value.Handler.IsBound())
		{
			Result.Add(Pair.Key);
		}
	}
	Result.Sort(FNameLexicalLess());
	return Result;
}
