#include "MMO/Runtime/MMOClientEventRouterSubsystem.h"

#include "MMO/Runtime/MMOClientBusinessSubsystem.h"

#include "Engine/GameInstance.h"

void UMMOClientEventRouterSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UMMOClientBusinessSubsystem>();
	BusinessSubsystem = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientBusinessSubsystem>()
		: nullptr;
}

void UMMOClientEventRouterSubsystem::Deinitialize()
{
	Reducers.Reset();
	BusinessSubsystem.Reset();
	Super::Deinitialize();
}

bool UMMOClientEventRouterSubsystem::RegisterReducer(
	FName FeatureId,
	FName EventType,
	const UScriptStruct* ExpectedPayloadType,
	UObject* Owner,
	const FMMOClientEventReducer& Reducer,
	FString& OutError,
	bool bAllowWhenDegraded)
{
	OutError.Reset();
	if (FeatureId.IsNone() || EventType.IsNone() || !IsValid(ExpectedPayloadType)
		|| !IsValid(Owner) || !Reducer.IsBound())
	{
		OutError = TEXT("event_reducer_registration_invalid");
		return false;
	}
	if (FReducerEntry* Existing = Reducers.Find(EventType))
	{
		if (Existing->Owner.IsValid() && Existing->Reducer.IsBound())
		{
			OutError = TEXT("event_reducer_already_registered");
			return false;
		}
		Reducers.Remove(EventType);
	}
	if (!BusinessSubsystem.IsValid() || !BusinessSubsystem->HasFeature(FeatureId))
	{
		OutError = TEXT("event_feature_not_registered");
		return false;
	}

	FReducerEntry Entry;
	Entry.FeatureId = FeatureId;
	Entry.ExpectedPayloadType = ExpectedPayloadType;
	Entry.Owner = Owner;
	Entry.Reducer = Reducer;
	Entry.bAllowWhenDegraded = bAllowWhenDegraded;
	Reducers.Add(EventType, MoveTemp(Entry));
	return true;
}

bool UMMOClientEventRouterSubsystem::UnregisterReducer(
	FName EventType, UObject* Owner)
{
	const FReducerEntry* Entry = Reducers.Find(EventType);
	if (!Entry || Entry->Owner.Get() != Owner) return false;
	Reducers.Remove(EventType);
	return true;
}

void UMMOClientEventRouterSubsystem::UnregisterReducers(UObject* Owner)
{
	if (!Owner) return;
	for (auto Iterator = Reducers.CreateIterator(); Iterator; ++Iterator)
	{
		if (Iterator.Value().Owner.Get() == Owner) Iterator.RemoveCurrent();
	}
}

bool UMMOClientEventRouterSubsystem::RouteEvent(
	const FMMOClientEventEnvelope& Envelope,
	FMMOClientError& OutError,
	EMMOClientApplyResult& OutResult)
{
	OutError = {};
	OutResult = EMMOClientApplyResult::Invalid;
	UMMOClientBusinessSubsystem* Business = BusinessSubsystem.Get();
	FReducerEntry* Entry = Reducers.Find(Envelope.EventType);
	if (!Business)
	{
		OutError.Category = EMMOClientErrorCategory::Internal;
		OutError.ReasonKey = TEXT("business_runtime_unavailable");
		return false;
	}
	if (!Entry || Entry->FeatureId != Envelope.FeatureId || !Entry->Owner.IsValid()
		|| !Entry->Reducer.IsBound())
	{
		OutError.Category = EMMOClientErrorCategory::Dispatch;
		OutError.ReasonKey = TEXT("event_reducer_missing");
		return false;
	}
	FMMOClientFeatureState FeatureState;
	if (!Business->GetFeatureState(Envelope.FeatureId, FeatureState)
		|| (FeatureState.Status != EMMOClientFeatureStatus::Ready
			&& !(Entry->bAllowWhenDegraded
				&& FeatureState.Status == EMMOClientFeatureStatus::Degraded)))
	{
		OutError.Category = EMMOClientErrorCategory::Dispatch;
		OutError.ReasonKey = TEXT("event_feature_not_ready");
		return false;
	}
	if (Envelope.SessionEpoch != Business->GetSessionEpoch())
	{
		OutError.Category = EMMOClientErrorCategory::Session;
		OutError.ReasonKey = TEXT("stale_session_epoch");
		OutResult = EMMOClientApplyResult::Stale;
		return false;
	}

	const UScriptStruct* ActualPayloadType = Envelope.Payload.GetScriptStruct();
	const UScriptStruct* ExpectedPayloadType = Entry->ExpectedPayloadType.Get();
	if (!ActualPayloadType || !ExpectedPayloadType
		|| !ActualPayloadType->IsChildOf(ExpectedPayloadType))
	{
		OutError.Category = EMMOClientErrorCategory::Protocol;
		OutError.ReasonKey = TEXT("event_payload_type_invalid");
		return false;
	}

	const TWeakObjectPtr<UObject> ReducerOwner = Entry->Owner;
	const FMMOClientEventReducer Reducer = Entry->Reducer;
	if (!ReducerOwner.IsValid() || !Reducer.IsBound())
	{
		OutError.Category = EMMOClientErrorCategory::Dispatch;
		OutError.ReasonKey = TEXT("event_reducer_removed");
		return false;
	}
	OutResult = Reducer.Execute(Envelope, OutError);
	// Reducers may publish store notifications. If one of those observers resets
	// the session, the result belongs to the old epoch and must not mutate
	// feature readiness or publish an Applied state change afterward.
	if (Envelope.SessionEpoch != Business->GetSessionEpoch())
	{
		OutError = {};
		OutError.Category = EMMOClientErrorCategory::Session;
		OutError.ReasonKey = TEXT("stale_session_epoch_after_reduce");
		OutResult = EMMOClientApplyResult::Stale;
		return false;
	}
	if ((OutResult == EMMOClientApplyResult::Invalid
		|| OutResult == EMMOClientApplyResult::NeedsResync) && !OutError.IsSet())
	{
		OutError.Category = EMMOClientErrorCategory::Protocol;
		OutError.ReasonKey = OutResult == EMMOClientApplyResult::NeedsResync
			? FName(TEXT("feature_resync_required"))
			: FName(TEXT("event_reducer_rejected"));
	}
	if (OutResult == EMMOClientApplyResult::NeedsResync)
	{
		Business->SetFeatureStatus(Envelope.FeatureId,
			EMMOClientFeatureStatus::Degraded, OutError.ReasonKey);
	}

	FMMOClientStateChange Change;
	Change.FeatureId = Envelope.FeatureId;
	Change.EventType = Envelope.EventType;
	Change.SessionEpoch = Envelope.SessionEpoch;
	Change.Sequence = Envelope.Sequence;
	Change.AggregateId = Envelope.AggregateId;
	Change.Revision = Envelope.Revision;
	Change.Result = OutResult;
	OnStateChange.Broadcast(Change);
	return OutResult == EMMOClientApplyResult::Applied
		|| OutResult == EMMOClientApplyResult::Duplicate
		|| OutResult == EMMOClientApplyResult::Stale;
}

bool UMMOClientEventRouterSubsystem::HasReducer(FName EventType) const
{
	const FReducerEntry* Entry = Reducers.Find(EventType);
	return Entry && Entry->Owner.IsValid() && Entry->Reducer.IsBound();
}

TArray<FName> UMMOClientEventRouterSubsystem::GetRegisteredEventTypes() const
{
	TArray<FName> Result;
	for (const TPair<FName, FReducerEntry>& Pair : Reducers)
	{
		if (Pair.Value.Owner.IsValid() && Pair.Value.Reducer.IsBound())
		{
			Result.Add(Pair.Key);
		}
	}
	Result.Sort(FNameLexicalLess());
	return Result;
}
