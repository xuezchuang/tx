#include "MMO/MMOClientMovementStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientStateSubsystem.h"

namespace
{
	bool IsFiniteVector(const FVector& Value)
	{
		return !Value.ContainsNaN()
			&& FMath::IsFinite(Value.X) && FMath::IsFinite(Value.Y) && FMath::IsFinite(Value.Z);
	}

	bool IsFiniteRotation(const FRotator& Value)
	{
		return !Value.ContainsNaN()
			&& FMath::IsFinite(Value.Pitch) && FMath::IsFinite(Value.Yaw)
			&& FMath::IsFinite(Value.Roll);
	}

	bool ValidateInput(const FMMOClientMovementInputSample& Sample, FString& OutError)
	{
		if (Sample.EntityId <= 0 || Sample.ClientSequence <= 0 || Sample.ClientTimestampMs < 0
			|| !IsFiniteVector(Sample.Location) || !IsFiniteRotation(Sample.Rotation)
			|| !IsFiniteVector(Sample.Velocity) || !IsFiniteVector(Sample.InputDirection)
			|| Sample.InputDirection.SizeSquared() > 1.1025
			|| static_cast<uint8>(Sample.MovementMode)
				> static_cast<uint8>(EMMOClientMovementMode::Teleporting))
		{
			OutError = TEXT("movement_input_invalid");
			return false;
		}
		return true;
	}

	bool ValidateSnapshot(const FMMOClientMovementSnapshot& Snapshot, FString& OutError)
	{
		if (Snapshot.EntityId <= 0 || Snapshot.ServerSequence <= 0
			|| Snapshot.AcknowledgedClientSequence < 0 || Snapshot.ServerTimestampMs < 0
			|| Snapshot.TeleportToken < 0 || Snapshot.Revision <= 0
			|| !IsFiniteVector(Snapshot.Location) || !IsFiniteRotation(Snapshot.Rotation)
			|| !IsFiniteVector(Snapshot.Velocity)
			|| static_cast<uint8>(Snapshot.MovementMode)
				> static_cast<uint8>(EMMOClientMovementMode::Teleporting))
		{
			OutError = TEXT("movement_snapshot_invalid");
			return false;
		}
		return true;
	}
}

void UMMOClientMovementStateSubsystem::Deinitialize()
{
	ClearAuthoritativeMovementState();
	Super::Deinitialize();
}

bool UMMOClientMovementStateSubsystem::RecordLocalInput(
	const FMMOClientMovementInputSample& Sample, FString& OutError)
{
	if (!ValidateInput(Sample, OutError)) return false;
	if (!IsLocalEntity(Sample.EntityId))
	{
		OutError = TEXT("movement_input_not_local_entity");
		return false;
	}
	if (Sample.ClientSequence <= LastLocalInputSequence)
	{
		OutError = TEXT("movement_input_sequence_not_increasing");
		return false;
	}
	if (!PendingLocalInputs.IsEmpty()
		&& Sample.ClientTimestampMs < PendingLocalInputs.Last().ClientTimestampMs)
	{
		OutError = TEXT("movement_input_time_regressed");
		return false;
	}
	LastLocalInputSequence = Sample.ClientSequence;
	PendingLocalInputs.Add(Sample);
	if (PendingLocalInputs.Num() > MaximumPendingInputs)
	{
		PendingLocalInputs.RemoveAt(
			0, PendingLocalInputs.Num() - MaximumPendingInputs, EAllowShrinking::No);
	}
	OnMovementInputSampleReady.Broadcast(Sample);
	OutError.Reset();
	return true;
}

bool UMMOClientMovementStateSubsystem::ApplyServerSnapshot(
	const FMMOClientMovementSnapshot& Snapshot, FString& OutError)
{
	if (!ValidateSnapshot(Snapshot, OutError)) return false;
	FEntityMovementBuffer& Buffer = MovementByEntityId.FindOrAdd(Snapshot.EntityId);
	if (Buffer.bHasLatest && Snapshot.ServerSequence <= Buffer.Latest.ServerSequence)
	{
		OutError = TEXT("movement_server_sequence_not_increasing");
		return false;
	}
	if (Buffer.bHasLatest && Snapshot.Revision < Buffer.Latest.Revision)
	{
		OutError = TEXT("movement_revision_regressed");
		return false;
	}
	const bool bLocal = IsLocalEntity(Snapshot.EntityId);
	if (bLocal && (Snapshot.AcknowledgedClientSequence < LastAcknowledgedClientSequence
		|| Snapshot.AcknowledgedClientSequence > LastLocalInputSequence))
	{
		OutError = TEXT("movement_acknowledgement_invalid");
		return false;
	}
	if (Buffer.bHasLatest)
	{
		Buffer.Previous = Buffer.Latest;
		Buffer.bHasPrevious = true;
	}
	Buffer.Latest = Snapshot;
	Buffer.bHasLatest = true;

	if (bLocal)
	{
		LastAcknowledgedClientSequence = Snapshot.AcknowledgedClientSequence;
		FMMOClientMovementInputSample Reference;
		bool bHasReference = false;
		for (const FMMOClientMovementInputSample& Input : PendingLocalInputs)
		{
			if (Input.ClientSequence == Snapshot.AcknowledgedClientSequence)
			{
				Reference = Input;
				bHasReference = true;
				break;
			}
		}
		PendingLocalInputs.RemoveAll([&Snapshot](const FMMOClientMovementInputSample& Input)
		{
			return Input.ClientSequence <= Snapshot.AcknowledgedClientSequence;
		});
		FMMOClientMovementCorrection Correction;
		Correction.Snapshot = Snapshot;
		Correction.PositionError = bHasReference
			? FVector::Distance(Reference.Location, Snapshot.Location) : 0.0f;
		Correction.RotationErrorDegrees = bHasReference
			? FMath::Abs(FMath::FindDeltaAngleDegrees(Reference.Rotation.Yaw, Snapshot.Rotation.Yaw))
			: 0.0f;
		Correction.bHardCorrection = (Snapshot.TeleportToken != 0
			&& Snapshot.TeleportToken != LastLocalTeleportToken)
			|| Correction.PositionError >= HardCorrectionDistance;
		LastLocalTeleportToken = Snapshot.TeleportToken;
		LastLocalCorrection = Correction;
		OnLocalMovementCorrection.Broadcast(Correction);
	}
	OnMovementSnapshotChanged.Broadcast(Snapshot.EntityId);
	OutError.Reset();
	return true;
}

void UMMOClientMovementStateSubsystem::ClearAuthoritativeMovementState()
{
	const bool bHadState = !MovementByEntityId.IsEmpty() || !PendingLocalInputs.IsEmpty();
	MovementByEntityId.Reset();
	PendingLocalInputs.Reset();
	LastLocalInputSequence = 0;
	LastAcknowledgedClientSequence = 0;
	LastLocalTeleportToken = 0;
	LastLocalCorrection = FMMOClientMovementCorrection{};
	if (bHadState) OnMovementSnapshotChanged.Broadcast(0);
}

bool UMMOClientMovementStateSubsystem::FindLatestSnapshot(
	const int64 EntityId, FMMOClientMovementSnapshot& OutSnapshot) const
{
	OutSnapshot = FMMOClientMovementSnapshot{};
	const FEntityMovementBuffer* Buffer = MovementByEntityId.Find(EntityId);
	if (!Buffer || !Buffer->bHasLatest) return false;
	OutSnapshot = Buffer->Latest;
	return true;
}

bool UMMOClientMovementStateSubsystem::SampleRemoteEntityAtServerTime(
	const int64 EntityId, const int64 RenderServerTimeMs,
	FMMOClientMovementSnapshot& OutSnapshot) const
{
	OutSnapshot = FMMOClientMovementSnapshot{};
	const FEntityMovementBuffer* Buffer = MovementByEntityId.Find(EntityId);
	if (!Buffer || !Buffer->bHasLatest || RenderServerTimeMs < 0) return false;
	OutSnapshot = Buffer->Latest;
	if (Buffer->bHasPrevious
		&& RenderServerTimeMs >= Buffer->Previous.ServerTimestampMs
		&& RenderServerTimeMs <= Buffer->Latest.ServerTimestampMs
		&& Buffer->Latest.ServerTimestampMs > Buffer->Previous.ServerTimestampMs)
	{
		const double Alpha = static_cast<double>(RenderServerTimeMs
			- Buffer->Previous.ServerTimestampMs)
			/ static_cast<double>(Buffer->Latest.ServerTimestampMs
				- Buffer->Previous.ServerTimestampMs);
		OutSnapshot.Location = FMath::Lerp(
			Buffer->Previous.Location, Buffer->Latest.Location, Alpha);
		OutSnapshot.Velocity = FMath::Lerp(
			Buffer->Previous.Velocity, Buffer->Latest.Velocity, Alpha);
		OutSnapshot.Rotation = FQuat::Slerp(
			Buffer->Previous.Rotation.Quaternion(),
			Buffer->Latest.Rotation.Quaternion(), Alpha).Rotator();
		OutSnapshot.ServerTimestampMs = RenderServerTimeMs;
	}
	else if (RenderServerTimeMs > Buffer->Latest.ServerTimestampMs)
	{
		const int64 DeltaMs = FMath::Min(
			RenderServerTimeMs - Buffer->Latest.ServerTimestampMs, MaximumExtrapolationMs);
		OutSnapshot.Location += OutSnapshot.Velocity
			* (static_cast<double>(DeltaMs) / 1000.0);
		OutSnapshot.ServerTimestampMs = Buffer->Latest.ServerTimestampMs + DeltaMs;
	}
	return true;
}

bool UMMOClientMovementStateSubsystem::IsLocalEntity(const int64 EntityId) const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UMMOClientStateSubsystem* ClientState = GameInstance
		? GameInstance->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
	return ClientState && ClientState->HasAuthoritativeState()
		&& ClientState->GetStateViewRef().Character.EntityId == EntityId;
}
