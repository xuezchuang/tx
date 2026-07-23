#include "MMO/MMOActionBarPreferenceSubsystem.h"

#include "Misc/ConfigCacheIni.h"

namespace
{
	constexpr uint32 ActionBarPreferenceSchemaVersion = 1;
	constexpr TCHAR ActionBarPreferenceSection[] =
		TEXT("/Script/GameClient.MMOActionBarPreferences");
}

bool UMMOActionBarPreferenceSubsystem::LoadBindings(
	const FMMOActionBarPreferenceKey& Key,
	TArray<FMMOClientActionBarSlot>& OutBindings,
	uint64& OutCatalogFingerprint) const
{
	OutBindings.Reset();
	OutCatalogFingerprint = 0;
	if (!Key.IsValid() || !GConfig) return false;

	FString Encoded;
	if (!GConfig->GetString(ActionBarPreferenceSection,
		*MakeStorageKey(Key), Encoded, GGameUserSettingsIni))
	{
		return true;
	}
	return DecodeBindings(Encoded, OutBindings, OutCatalogFingerprint);
}

bool UMMOActionBarPreferenceSubsystem::SaveBindings(
	const FMMOActionBarPreferenceKey& Key,
	const uint64 CatalogFingerprint,
	const TArray<FMMOClientActionBarSlot>& Bindings) const
{
	if (!Key.IsValid() || !GConfig) return false;
	FString Encoded;
	if (!EncodeBindings(CatalogFingerprint, Bindings, Encoded)) return false;
	GConfig->SetString(ActionBarPreferenceSection,
		*MakeStorageKey(Key), *Encoded, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	return true;
}

FString UMMOActionBarPreferenceSubsystem::MakeStorageKey(
	const FMMOActionBarPreferenceKey& Key)
{
	return FString::Printf(TEXT("Profile_v1_%d_%lld_%lld"),
		Key.ServerId, Key.AccountId, Key.CharacterId);
}

bool UMMOActionBarPreferenceSubsystem::EncodeBindings(
	const uint64 CatalogFingerprint,
	const TArray<FMMOClientActionBarSlot>& Bindings,
	FString& OutEncoded)
{
	OutEncoded.Reset();
	if (Bindings.Num() > USkillComponent::ActionBarSlotCount) return false;

	TArray<FMMOClientActionBarSlot> Sorted = Bindings;
	Sorted.Sort([](const FMMOClientActionBarSlot& Left,
		const FMMOClientActionBarSlot& Right)
	{
		return Left.SlotIndex < Right.SlotIndex;
	});
	TSet<int32> SeenSlots;
	TSet<int64> SeenSkills;
	TArray<FString> Entries;
	Entries.Reserve(Sorted.Num());
	for (const FMMOClientActionBarSlot& Binding : Sorted)
	{
		if (Binding.SlotIndex < 0
			|| Binding.SlotIndex >= USkillComponent::ActionBarSlotCount
			|| Binding.SkillId <= 0
			|| SeenSlots.Contains(Binding.SlotIndex)
			|| SeenSkills.Contains(Binding.SkillId))
		{
			return false;
		}
		SeenSlots.Add(Binding.SlotIndex);
		SeenSkills.Add(Binding.SkillId);
		Entries.Add(FString::Printf(TEXT("%d:%lld"),
			Binding.SlotIndex, Binding.SkillId));
	}
	OutEncoded = FString::Printf(TEXT("%u|%llu|%s"),
		ActionBarPreferenceSchemaVersion,
		static_cast<unsigned long long>(CatalogFingerprint),
		*FString::Join(Entries, TEXT(",")));
	return true;
}

bool UMMOActionBarPreferenceSubsystem::DecodeBindings(
	const FString& Encoded,
	TArray<FMMOClientActionBarSlot>& OutBindings,
	uint64& OutCatalogFingerprint)
{
	OutBindings.Reset();
	OutCatalogFingerprint = 0;
	TArray<FString> Parts;
	Encoded.ParseIntoArray(Parts, TEXT("|"), false);
	uint32 SchemaVersion = 0;
	if (Parts.Num() != 3
		|| !LexTryParseString(SchemaVersion, *Parts[0])
		|| SchemaVersion != ActionBarPreferenceSchemaVersion
		|| !LexTryParseString(OutCatalogFingerprint, *Parts[1]))
	{
		return false;
	}
	if (Parts[2].IsEmpty()) return true;

	TArray<FString> Entries;
	Parts[2].ParseIntoArray(Entries, TEXT(","), false);
	if (Entries.IsEmpty()
		|| Entries.Num() > USkillComponent::ActionBarSlotCount) return false;
	TSet<int32> SeenSlots;
	TSet<int64> SeenSkills;
	for (const FString& Entry : Entries)
	{
		FString SlotText;
		FString SkillText;
		int32 SlotIndex = INDEX_NONE;
		int64 SkillId = 0;
		if (!Entry.Split(TEXT(":"), &SlotText, &SkillText,
			ESearchCase::CaseSensitive, ESearchDir::FromStart)
			|| SkillText.Contains(TEXT(":"))
			|| !LexTryParseString(SlotIndex, *SlotText)
			|| !LexTryParseString(SkillId, *SkillText)
			|| SlotIndex < 0
			|| SlotIndex >= USkillComponent::ActionBarSlotCount
			|| SkillId <= 0
			|| SeenSlots.Contains(SlotIndex)
			|| SeenSkills.Contains(SkillId))
		{
			OutBindings.Reset();
			OutCatalogFingerprint = 0;
			return false;
		}
		SeenSlots.Add(SlotIndex);
		SeenSkills.Add(SkillId);
		OutBindings.Add({SlotIndex, SkillId});
	}
	OutBindings.Sort([](const FMMOClientActionBarSlot& Left,
		const FMMOClientActionBarSlot& Right)
	{
		return Left.SlotIndex < Right.SlotIndex;
	});
	return true;
}
