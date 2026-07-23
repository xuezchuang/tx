#pragma once

#include "CoreMinimal.h"
#include "Skill/SkillComponent.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOActionBarPreferenceSubsystem.generated.h"

USTRUCT()
struct GAMECLIENT_API FMMOActionBarPreferenceKey
{
	GENERATED_BODY()

	int32 ServerId = 0;
	int64 AccountId = 0;
	int64 CharacterId = 0;

	bool IsValid() const
	{
		return ServerId > 0 && AccountId > 0 && CharacterId > 0;
	}
};

// Action-bar bindings are presentation/input preferences. The authoritative
// server still validates learned skills, readiness, resources, cooldowns and
// targets for every cast.
UCLASS()
class GAMECLIENT_API UMMOActionBarPreferenceSubsystem
	: public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	bool LoadBindings(
		const FMMOActionBarPreferenceKey& Key,
		TArray<FMMOClientActionBarSlot>& OutBindings,
		uint64& OutCatalogFingerprint) const;
	bool SaveBindings(
		const FMMOActionBarPreferenceKey& Key,
		uint64 CatalogFingerprint,
		const TArray<FMMOClientActionBarSlot>& Bindings) const;

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FMMOActionBarPreferenceCodecTest;
#endif
	static FString MakeStorageKey(const FMMOActionBarPreferenceKey& Key);
	static bool EncodeBindings(
		uint64 CatalogFingerprint,
		const TArray<FMMOClientActionBarSlot>& Bindings,
		FString& OutEncoded);
	static bool DecodeBindings(
		const FString& Encoded,
		TArray<FMMOClientActionBarSlot>& OutBindings,
		uint64& OutCatalogFingerprint);
};
