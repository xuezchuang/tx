#pragma once

#include "CoreMinimal.h"
#include "MMOMovementTypes.generated.h"

UENUM(BlueprintType)
enum class EMMOClientMovementMode : uint8
{
	Grounded = 0,
	Falling = 1,
	Swimming = 2,
	Flying = 3,
	Mounted = 4,
	Knockback = 5,
	Rooted = 6,
	Teleporting = 7
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMovementInputSample
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 ClientSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 ClientTimestampMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	FVector Velocity = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	FVector InputDirection = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	EMMOClientMovementMode MovementMode = EMMOClientMovementMode::Grounded;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	bool bJumpPressed = false;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	bool bSprintRequested = false;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMovementSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 EntityId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 ServerSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 AcknowledgedClientSequence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 ServerTimestampMs = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	FVector Velocity = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	EMMOClientMovementMode MovementMode = EMMOClientMovementMode::Grounded;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 TeleportToken = 0;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	int64 Revision = 0;
};

USTRUCT(BlueprintType)
struct GAMEPROTOCOL_API FMMOClientMovementCorrection
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	FMMOClientMovementSnapshot Snapshot;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	float PositionError = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	float RotationErrorDegrees = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "MMO|Movement")
	bool bHardCorrection = false;
};
