#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOMovementTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOClientMovementStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOMovementInputSampleReadySignature, const FMMOClientMovementInputSample&, Sample);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOMovementSnapshotChangedSignature, int64, EntityId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnMMOLocalMovementCorrectionSignature, const FMMOClientMovementCorrection&, Correction);

UCLASS()
class GAMECLIENT_API UMMOClientMovementStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Movement")
	FOnMMOMovementInputSampleReadySignature OnMovementInputSampleReady;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Movement")
	FOnMMOMovementSnapshotChangedSignature OnMovementSnapshotChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Movement")
	FOnMMOLocalMovementCorrectionSignature OnLocalMovementCorrection;

	bool RecordLocalInput(const FMMOClientMovementInputSample& Sample, FString& OutError);
	bool ApplyServerSnapshot(const FMMOClientMovementSnapshot& Snapshot, FString& OutError);

	void ClearAuthoritativeMovementState();

	UFUNCTION(BlueprintPure, Category = "MMO|Movement")
	bool FindLatestSnapshot(int64 EntityId, FMMOClientMovementSnapshot& OutSnapshot) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Movement")
	bool SampleRemoteEntityAtServerTime(
		int64 EntityId, int64 RenderServerTimeMs, FMMOClientMovementSnapshot& OutSnapshot) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Movement")
	TArray<FMMOClientMovementInputSample> GetPendingLocalInputs() const { return PendingLocalInputs; }

	UFUNCTION(BlueprintPure, Category = "MMO|Movement")
	int64 GetLastAcknowledgedClientSequence() const { return LastAcknowledgedClientSequence; }

	UFUNCTION(BlueprintPure, Category = "MMO|Movement")
	FMMOClientMovementCorrection GetLastLocalCorrection() const { return LastLocalCorrection; }

private:
	struct FEntityMovementBuffer
	{
		FMMOClientMovementSnapshot Previous;
		FMMOClientMovementSnapshot Latest;
		bool bHasPrevious = false;
		bool bHasLatest = false;
	};

	bool IsLocalEntity(int64 EntityId) const;

	TMap<int64, FEntityMovementBuffer> MovementByEntityId;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Movement")
	TArray<FMMOClientMovementInputSample> PendingLocalInputs;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Movement")
	FMMOClientMovementCorrection LastLocalCorrection;

	int64 LastLocalInputSequence = 0;
	int64 LastAcknowledgedClientSequence = 0;
	int64 LastLocalTeleportToken = 0;
	int32 MaximumPendingInputs = 128;
	int64 MaximumExtrapolationMs = 250;
	float HardCorrectionDistance = 500.0f;
};
