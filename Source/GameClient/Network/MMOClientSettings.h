#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "MMOClientSettings.generated.h"

UCLASS(Config = Game, DefaultConfig)
class GAMECLIENT_API UMMOClientSettings : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network")
	FString ServerHost = TEXT("127.0.0.1");

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1", ClampMax = "65535"))
	int32 LoginPort = 15000;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1", ClampMax = "65535"))
	int32 GatePort = 14060;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "0", ClampMax = "255"))
	int32 LegacyInitialRCode = 130;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1"))
	int32 LegacyProtocolVersion = 20180408;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1", ClampMax = "16777216"))
	int32 MaxFrameBytes = 1048576;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1024", ClampMax = "1048576"))
	int32 ReceiveChunkBytes = 65536;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1.0"))
	float ConnectTimeoutSeconds = 10.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1.0"))
	float HeartbeatIntervalSeconds = 20.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "2.0"))
	float HeartbeatTimeoutSeconds = 75.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1.0"))
	float DomainRequestTimeoutSeconds = 15.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "0.1", ClampMax = "30.0"))
	float RuntimeFragmentTimeoutSeconds = 2.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "0", ClampMax = "20"))
	int32 SkillBookBusyRetryLimit = 6;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "0.05"))
	float SkillBookBusyRetryInitialDelaySeconds = 0.25f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "0.05"))
	float SkillBookBusyRetryMaximumDelaySeconds = 4.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1.0"))
	float SkillBookBusyRetryWindowSeconds = 30.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "0.1"))
	float ReconnectInitialDelaySeconds = 1.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network", meta = (ClampMin = "1.0"))
	float ReconnectMaximumDelaySeconds = 30.0f;

	UPROPERTY(Config, EditAnywhere, Category = "MMO|Network")
	bool bAutoReconnect = true;
};
