#include "MMO/MMOActionBarPreferenceSubsystem.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOActionBarPreferenceCodecTest,
	"GameClient.MMO.ActionBar.PreferenceCodec",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOActionBarPreferenceCodecTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	TArray<FMMOClientActionBarSlot> Source;
	Source.Add({29, 11207});
	Source.Add({0, 11001});
	FString Encoded;
	TestTrue(TEXT("Valid boundary slots encode"),
		UMMOActionBarPreferenceSubsystem::EncodeBindings(
			0x123456789abcdefULL, Source, Encoded));

	TArray<FMMOClientActionBarSlot> Decoded;
	uint64 Fingerprint = 0;
	TestTrue(TEXT("Encoded preferences decode"),
		UMMOActionBarPreferenceSubsystem::DecodeBindings(
			Encoded, Decoded, Fingerprint));
	TestEqual(TEXT("Catalog fingerprint round-trips"),
		Fingerprint, 0x123456789abcdefULL);
	TestEqual(TEXT("Both bindings round-trip"), Decoded.Num(), 2);
	TestEqual(TEXT("Bindings are canonicalized by slot"), Decoded[0].SlotIndex, 0);
	TestEqual(TEXT("Upper boundary slot is retained"), Decoded[1].SlotIndex, 29);

	TestFalse(TEXT("Unknown schemas are rejected"),
		UMMOActionBarPreferenceSubsystem::DecodeBindings(
			TEXT("2|1|0:11001"), Decoded, Fingerprint));
	TestFalse(TEXT("Duplicate slots are rejected"),
		UMMOActionBarPreferenceSubsystem::DecodeBindings(
			TEXT("1|1|0:11001,0:11002"), Decoded, Fingerprint));
	TestFalse(TEXT("Duplicate skills are rejected"),
		UMMOActionBarPreferenceSubsystem::DecodeBindings(
			TEXT("1|1|0:11001,1:11001"), Decoded, Fingerprint));
	TestFalse(TEXT("Out-of-range slots are rejected"),
		UMMOActionBarPreferenceSubsystem::DecodeBindings(
			TEXT("1|1|30:11001"), Decoded, Fingerprint));
	return true;
}

#endif
