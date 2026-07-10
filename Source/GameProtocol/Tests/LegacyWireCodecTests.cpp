#include "Network/LegacyWireCodec.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace LegacyWire = GameProtocol::LegacyWire;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLegacyWireKnownBytesTest,
	"GameProtocol.LegacyWire.KnownBytes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLegacyWireKnownBytesTest::RunTest(const FString& Parameters)
{
	const TArray<uint8> Payload = {0xaa, 0x55};
	const TArray<uint8> Expected = {
		0xc6, 0xc7,
		0x88, 0x00, 0x00, 0x00,
		0xb6, 0x12,
		0xaa, 0x55
	};

	const TArray<uint8> Encoded = LegacyWire::EncodeFrame(0x1234, Payload);
	TestTrue(TEXT("Scalar XOR produces the expected little-endian frame"), Encoded == Expected);

	TArray<uint8> Buffer = Encoded;
	LegacyWire::FDecodedFrame Decoded;
	TestTrue(TEXT("Known frame decodes"), LegacyWire::TryDecode(Buffer, Decoded) == LegacyWire::EDecodeResult::FrameReady);
	TestEqual(TEXT("Known command round-trips"), Decoded.Command, static_cast<uint16>(0x1234));
	TestTrue(TEXT("Payload bytes are unchanged"), Decoded.Payload == Payload);
	TestEqual(TEXT("Decoded frame is consumed"), Buffer.Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLegacyWireFragmentationTest,
	"GameProtocol.LegacyWire.Fragmentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLegacyWireFragmentationTest::RunTest(const FString& Parameters)
{
	const TArray<uint8> Payload = {0x00, 0x11, 0x00, 0xff};
	const TArray<uint8> Encoded = LegacyWire::EncodeFrame(0x0201, Payload);
	TArray<uint8> Buffer;
	LegacyWire::FDecodedFrame Decoded;

	for (int32 Index = 0; Index < Encoded.Num(); ++Index)
	{
		Buffer.Add(Encoded[Index]);
		const LegacyWire::EDecodeResult Result = LegacyWire::TryDecode(Buffer, Decoded);

		if (Index + 1 < Encoded.Num())
		{
			TestTrue(TEXT("Every partial prefix needs more data"), Result == LegacyWire::EDecodeResult::NeedMore);
			TestEqual(TEXT("Partial data remains buffered"), Buffer.Num(), Index + 1);
		}
		else
		{
			TestTrue(TEXT("Final byte completes the frame"), Result == LegacyWire::EDecodeResult::FrameReady);
		}
	}

	TestEqual(TEXT("Fragmented command decodes"), Decoded.Command, static_cast<uint16>(0x0201));
	TestTrue(TEXT("Fragmented payload decodes unchanged"), Decoded.Payload == Payload);
	TestEqual(TEXT("Completed fragmented frame is consumed"), Buffer.Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLegacyWireStickyPacketsTest,
	"GameProtocol.LegacyWire.StickyPackets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLegacyWireStickyPacketsTest::RunTest(const FString& Parameters)
{
	const TArray<uint8> FirstPayload = {0x10};
	const TArray<uint8> SecondPayload = {0x20, 0x21};
	const TArray<uint8> FirstEncoded = LegacyWire::EncodeFrame(100, FirstPayload);
	const TArray<uint8> SecondEncoded = LegacyWire::EncodeFrame(200, SecondPayload);

	TArray<uint8> Buffer = FirstEncoded;
	Buffer.Append(SecondEncoded);
	LegacyWire::FDecodedFrame Decoded;

	TestTrue(TEXT("First sticky frame decodes"), LegacyWire::TryDecode(Buffer, Decoded) == LegacyWire::EDecodeResult::FrameReady);
	TestEqual(TEXT("First sticky command is returned"), Decoded.Command, static_cast<uint16>(100));
	TestTrue(TEXT("First sticky payload is returned"), Decoded.Payload == FirstPayload);
	TestTrue(TEXT("Second frame remains buffered"), Buffer == SecondEncoded);

	TestTrue(TEXT("Second sticky frame decodes"), LegacyWire::TryDecode(Buffer, Decoded) == LegacyWire::EDecodeResult::FrameReady);
	TestEqual(TEXT("Second sticky command is returned"), Decoded.Command, static_cast<uint16>(200));
	TestTrue(TEXT("Second sticky payload is returned"), Decoded.Payload == SecondPayload);
	TestEqual(TEXT("Both sticky frames are consumed"), Buffer.Num(), 0);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLegacyWireValidationTest,
	"GameProtocol.LegacyWire.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLegacyWireValidationTest::RunTest(const FString& Parameters)
{
	LegacyWire::FDecodedFrame Decoded;

	TArray<uint8> InvalidMagic = LegacyWire::EncodeFrame(1, TConstArrayView<uint8>());
	InvalidMagic[0] = 0;
	const TArray<uint8> OriginalInvalidMagic = InvalidMagic;
	TestTrue(TEXT("Invalid magic is rejected"), LegacyWire::TryDecode(InvalidMagic, Decoded) == LegacyWire::EDecodeResult::InvalidMagic);
	TestTrue(TEXT("Invalid magic does not consume data"), InvalidMagic == OriginalInvalidMagic);

	TArray<uint8> TooShort = {
		0xc6, 0xc7,
		0x85, 0x00, 0x00, 0x00,
		0x82, 0x00
	};
	const TArray<uint8> OriginalTooShort = TooShort;
	TestTrue(TEXT("Length below header size is rejected"), LegacyWire::TryDecode(TooShort, Decoded) == LegacyWire::EDecodeResult::InvalidLength);
	TestTrue(TEXT("Short invalid length does not consume data"), TooShort == OriginalTooShort);

	TArray<uint8> TooLarge = {
		0xc6, 0xc7,
		0x83, 0x00, 0x10, 0x00,
		0x82, 0x00
	};
	const TArray<uint8> OriginalTooLarge = TooLarge;
	TestTrue(TEXT("Length above the default maximum is rejected"), LegacyWire::TryDecode(TooLarge, Decoded) == LegacyWire::EDecodeResult::InvalidLength);
	TestTrue(TEXT("Large invalid length does not consume data"), TooLarge == OriginalTooLarge);

	return true;
}

#endif
