#include "MMO/Domain/WorldSessionWireProtocol.h"

#include "Misc/AutomationTest.h"

#include <limits>
#include <vector>

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOWorldSessionWireProtocolTest,
	"GameProtocol.WorldSession.Descriptor",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOWorldSessionWireProtocolTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	using namespace mmo;
	using namespace mmo::world_session_wire;
	TestEqual(TEXT("World-session command"), CommandWorldSessionDescriptor,
		static_cast<std::uint16_t>(3022));
	TestEqual(TEXT("World-session descriptor size"), DescriptorBytes,
		static_cast<std::size_t>(64));

	WorldSessionDescriptor Descriptor;
	Descriptor.account_id = AccountId{101};
	Descriptor.character_id = CharacterId{202};
	Descriptor.entity_id = EntityId{202};
	Descriptor.world_instance_id = WorldInstanceId{4'294'967'297ULL};
	Descriptor.server_id = 13;
	Descriptor.map_id = 7;
	Descriptor.layer = -1;
	Descriptor.line_id = 0;
	Descriptor.issued_at_ms = 9'876;
	std::vector<std::uint8_t> Encoded;
	TestTrue(TEXT("Authoritative descriptor encodes"),
		EncodeWorldSessionDescriptor(Descriptor, Encoded));
	TestEqual(TEXT("Descriptor has exact bytes"), Encoded.size(), DescriptorBytes);
	TestEqual(TEXT("Descriptor schema is little-endian"), Encoded[0],
		static_cast<std::uint8_t>(1));
	TestEqual(TEXT("Negative public layer uses canonical two's-complement"),
		Encoded[48], static_cast<std::uint8_t>(0xff));

	WorldSessionDescriptor Decoded;
	TestTrue(TEXT("Descriptor round trips canonically"),
		DecodeWorldSessionDescriptor(Encoded, Decoded));
	TestTrue(TEXT("Descriptor identity survives round trip"),
		Decoded.account_id == Descriptor.account_id
		&& Decoded.character_id == Descriptor.character_id
		&& Decoded.entity_id == Descriptor.entity_id
		&& Decoded.world_instance_id == Descriptor.world_instance_id
		&& Decoded.server_id == Descriptor.server_id
		&& Decoded.map_id == Descriptor.map_id
		&& Decoded.layer == Descriptor.layer
		&& Decoded.line_id == Descriptor.line_id
		&& Decoded.issued_at_ms == Descriptor.issued_at_ms);

	WorldSessionDescriptor Invalid = Descriptor;
	Invalid.world_instance_id = {};
	TestFalse(TEXT("Missing world authority is rejected"),
		EncodeWorldSessionDescriptor(Invalid, Encoded));
	Invalid = Descriptor;
	Invalid.layer = 0;
	TestFalse(TEXT("Layer zero is rejected"),
		EncodeWorldSessionDescriptor(Invalid, Encoded));
	Invalid = Descriptor;
	Invalid.issued_at_ms = 0;
	TestFalse(TEXT("Missing authority timestamp is rejected"),
		EncodeWorldSessionDescriptor(Invalid, Encoded));

	TestTrue(TEXT("Valid bytes can be restored"),
		EncodeWorldSessionDescriptor(Descriptor, Encoded));
	std::vector<std::uint8_t> Damaged = Encoded;
	Damaged.pop_back();
	TestFalse(TEXT("Truncated descriptor is rejected"),
		DecodeWorldSessionDescriptor(Damaged, Decoded));
	Damaged = Encoded;
	Damaged.push_back(0);
	TestFalse(TEXT("Trailing descriptor byte is rejected"),
		DecodeWorldSessionDescriptor(Damaged, Decoded));
	Damaged = Encoded;
	Damaged[4] = 1;
	TestFalse(TEXT("Reserved descriptor bits are rejected"),
		DecodeWorldSessionDescriptor(Damaged, Decoded));
	Damaged = Encoded;
	for (std::size_t Index = 56; Index < 64; ++Index) Damaged[Index] = 0xff;
	TestFalse(TEXT("Timestamp above signed range is rejected"),
		DecodeWorldSessionDescriptor(Damaged, Decoded));
	return true;
}

#endif
