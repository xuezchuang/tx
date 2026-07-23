#include "MMO/Domain/SkillWireProtocol.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillCastWireRoundTripTest,
	"GameProtocol.Skill.CastWireRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillCastWireRoundTripTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	mmo::SkillCastCommand Command;
	Command.skill_id = mmo::SkillId{11001};
	Command.target.kind = mmo::TargetKind::Entity;
	Command.target.entity = {mmo::EntityId{5001}, mmo::EntityKind::Monster};
	Command.target.position_centimeters = {125.0, -250.0, 30.0};
	Command.target.direction = {1.0, 0.0, 0.0};

	std::vector<std::uint8_t> Encoded;
	TestTrue(TEXT("Skill cast request encodes"),
		mmo::skill_wire::EncodeSkillCastRequest(mmo::RequestId{7001}, Command, Encoded));
	TestEqual(TEXT("Skill cast request has stable size"),
		static_cast<int32>(Encoded.size()),
		static_cast<int32>(mmo::skill_wire::CastRequestBytes));
	TestEqual(TEXT("Schema is little endian"), Encoded[0], static_cast<std::uint8_t>(1));
	TestEqual(TEXT("Schema high byte is zero"), Encoded[1], static_cast<std::uint8_t>(0));

	mmo::RequestId RequestId;
	mmo::SkillCastCommand Decoded;
	TestTrue(TEXT("Skill cast request decodes"),
		mmo::skill_wire::DecodeSkillCastRequest(Encoded, RequestId, Decoded));
	TestEqual(TEXT("Request id round trips"), RequestId.value, static_cast<std::uint64_t>(7001));
	TestEqual(TEXT("Skill id round trips"), Decoded.skill_id.value, static_cast<std::uint32_t>(11001));
	TestEqual(TEXT("Target entity round trips"), Decoded.target.entity.id.value,
		static_cast<std::uint64_t>(5001));
	TestEqual(TEXT("Signed position round trips"), Decoded.target.position_centimeters.y, -250.0);

	mmo::skill_wire::SkillCastWireResult Result;
	Result.request_id = mmo::RequestId{7001};
	Result.cast_id = mmo::CastId{9001};
	Result.caster_entity_id = mmo::EntityId{2001};
	Result.skill_id = mmo::SkillId{11001};
	Result.skill_level = 2;
	Result.phase = mmo::SkillCastPhase::Casting;
	Result.failure_reason = mmo::SkillCastFailureReason::None;
	Result.started_at_ms = 10'000;
	Result.completes_at_ms = 11'000;
	Result.server_timestamp_ms = 10'000;
	Result.skill_ready_at_ms = 11'000;
	Result.global_ready_at_ms = 11'000;
	Result.remaining_skill_energy = 75;
	TestTrue(TEXT("Skill cast result encodes"),
		mmo::skill_wire::EncodeSkillCastResult(Result, Encoded));
	TestEqual(TEXT("Skill cast result has stable size"),
		static_cast<int32>(Encoded.size()),
		static_cast<int32>(mmo::skill_wire::CastResultBytes));
	mmo::skill_wire::SkillCastWireResult DecodedResult;
	DecodedResult.synthetic_failure = true;
	TestTrue(TEXT("Skill cast result decodes"),
		mmo::skill_wire::DecodeSkillCastResult(Encoded, DecodedResult));
	TestFalse(TEXT("Synthetic client failure state is never decoded from the wire"),
		DecodedResult.synthetic_failure);
	TestEqual(TEXT("Global recovery round trips"), DecodedResult.global_ready_at_ms,
		static_cast<mmo::TimestampMs>(11'000));
	TestEqual(TEXT("Remaining energy round trips"), DecodedResult.remaining_skill_energy, 75);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillCastWireValidationTest,
	"GameProtocol.Skill.CastWireValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillCastWireValidationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	mmo::SkillCastCommand InvalidDirection;
	InvalidDirection.skill_id = mmo::SkillId{11001};
	InvalidDirection.target.kind = mmo::TargetKind::Direction;
	std::vector<std::uint8_t> Encoded;
	TestFalse(TEXT("Zero direction is rejected"),
		mmo::skill_wire::EncodeSkillCastRequest(
			mmo::RequestId{1}, InvalidDirection, Encoded));

	mmo::SkillCastCommand InvalidEntity;
	InvalidEntity.skill_id = mmo::SkillId{11001};
	InvalidEntity.target.kind = mmo::TargetKind::Entity;
	TestFalse(TEXT("Missing entity is rejected"),
		mmo::skill_wire::EncodeSkillCastRequest(
			mmo::RequestId{1}, InvalidEntity, Encoded));

	mmo::SkillCastCommand Direction;
	Direction.skill_id = mmo::SkillId{11001};
	Direction.target.kind = mmo::TargetKind::Direction;
	Direction.target.direction = {1.0, 0.0, 0.0};
	TestTrue(TEXT("Unit direction uses the agreed million scale"),
		mmo::skill_wire::EncodeSkillCastRequest(mmo::RequestId{2}, Direction, Encoded));
	TestEqual(TEXT("Direction X byte 0"), Encoded[36], static_cast<std::uint8_t>(0x40));
	TestEqual(TEXT("Direction X byte 1"), Encoded[37], static_cast<std::uint8_t>(0x42));
	TestEqual(TEXT("Direction X byte 2"), Encoded[38], static_cast<std::uint8_t>(0x0f));
	TestEqual(TEXT("Direction X byte 3"), Encoded[39], static_cast<std::uint8_t>(0x00));

	mmo::skill_wire::SkillCastWireResult Rejected;
	Rejected.request_id = mmo::RequestId{3};
	Rejected.skill_id = mmo::SkillId{11001};
	Rejected.phase = mmo::SkillCastPhase::Rejected;
	Rejected.failure_reason = mmo::SkillCastFailureReason::UnknownSkill;
	Rejected.server_timestamp_ms = 20'000;
	Rejected.remaining_skill_energy = 75;
	TestTrue(TEXT("A rejection without a resolved caster or level encodes"),
		mmo::skill_wire::EncodeSkillCastResult(Rejected, Encoded));
	mmo::skill_wire::SkillCastWireResult DecodedRejected;
	TestTrue(TEXT("A rejection without a resolved caster or level decodes"),
		mmo::skill_wire::DecodeSkillCastResult(Encoded, DecodedRejected));
	TestEqual(TEXT("Rejected failure round trips"),
		static_cast<uint8>(DecodedRejected.failure_reason),
		static_cast<uint8>(mmo::SkillCastFailureReason::UnknownSkill));

	Rejected.cast_id = mmo::CastId{9};
	TestFalse(TEXT("A rejected cast cannot claim a cast id"),
		mmo::skill_wire::EncodeSkillCastResult(Rejected, Encoded));
	Rejected.cast_id = {};
	Rejected.failure_reason = mmo::SkillCastFailureReason::Interrupted;
	TestFalse(TEXT("A rejected phase cannot carry an interrupted reason"),
		mmo::skill_wire::EncodeSkillCastResult(Rejected, Encoded));
	Rejected.failure_reason = mmo::SkillCastFailureReason::Cancelled;
	TestFalse(TEXT("A rejected phase cannot carry a cancelled reason"),
		mmo::skill_wire::EncodeSkillCastResult(Rejected, Encoded));

	mmo::skill_wire::SkillCastWireResult InvalidLifecycle;
	InvalidLifecycle.request_id = mmo::RequestId{4};
	InvalidLifecycle.cast_id = mmo::CastId{10};
	InvalidLifecycle.caster_entity_id = mmo::EntityId{20};
	InvalidLifecycle.skill_id = mmo::SkillId{11001};
	InvalidLifecycle.skill_level = 1;
	InvalidLifecycle.phase = mmo::SkillCastPhase::Completed;
	InvalidLifecycle.failure_reason = mmo::SkillCastFailureReason::ServerBusy;
	InvalidLifecycle.started_at_ms = 30'000;
	InvalidLifecycle.completes_at_ms = 30'000;
	InvalidLifecycle.server_timestamp_ms = 30'000;
	TestFalse(TEXT("A completed cast cannot carry a rejection reason"),
		mmo::skill_wire::EncodeSkillCastResult(InvalidLifecycle, Encoded));
	InvalidLifecycle.failure_reason = mmo::SkillCastFailureReason::None;
	InvalidLifecycle.completes_at_ms = 29'999;
	TestFalse(TEXT("A cast cannot complete before it starts"),
		mmo::skill_wire::EncodeSkillCastResult(InvalidLifecycle, Encoded));
	InvalidLifecycle.phase = mmo::SkillCastPhase::Uninitialized;
	InvalidLifecycle.completes_at_ms = 30'000;
	TestFalse(TEXT("An uninitialized phase is not a wire result"),
		mmo::skill_wire::EncodeSkillCastResult(InvalidLifecycle, Encoded));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillCastCrossServerGoldenTest,
	"GameProtocol.Skill.CrossServerGolden",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillCastCrossServerGoldenTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	mmo::SkillCastCommand Command;
	Command.skill_id = mmo::SkillId{0x11223344U};
	Command.target.kind = mmo::TargetKind::Direction;
	Command.target.position_centimeters = {1.0, -2.0, 3.0};
	Command.target.direction = {1.0, -1.0, 0.0};
	std::vector<std::uint8_t> Encoded;
	TestTrue(TEXT("Cross-server request encodes"),
		mmo::skill_wire::EncodeSkillCastRequest(
			mmo::RequestId{0x0102030405060708ULL}, Command, Encoded));
	const std::vector<std::uint8_t> ExpectedRequest = {
		0x01,0x00, 0x08,0x07,0x06,0x05,0x04,0x03,0x02,0x01,
		0x44,0x33,0x22,0x11, 0x04,0x00,
		0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
		0x01,0x00,0x00,0x00, 0xfe,0xff,0xff,0xff, 0x03,0x00,0x00,0x00,
		0x40,0x42,0x0f,0x00, 0xc0,0xbd,0xf0,0xff, 0x00,0x00,0x00,0x00};
	TestTrue(TEXT("Request bytes match the server golden fixture"),
		Encoded == ExpectedRequest);

	mmo::skill_wire::SkillCastWireResult Result;
	Result.request_id = mmo::RequestId{0x0102030405060708ULL};
	Result.cast_id = mmo::CastId{0x1112131415161718ULL};
	Result.caster_entity_id = mmo::EntityId{0x2122232425262728ULL};
	Result.skill_id = mmo::SkillId{0x11223344U};
	Result.skill_level = 0x5566U;
	Result.phase = mmo::SkillCastPhase::Completed;
	Result.failure_reason = mmo::SkillCastFailureReason::None;
	Result.started_at_ms = 0x3132333435363738LL;
	Result.completes_at_ms = 0x4142434445464748LL;
	Result.server_timestamp_ms = 0x5152535455565758LL;
	Result.skill_ready_at_ms = 0x6162636465666768LL;
	Result.global_ready_at_ms = 0x7172737475767778LL;
	Result.remaining_skill_energy = 0x10203040;
	TestTrue(TEXT("Cross-server result encodes"),
		mmo::skill_wire::EncodeSkillCastResult(Result, Encoded));
	const std::vector<std::uint8_t> ExpectedResult = {
		0x01,0x00, 0x08,0x07,0x06,0x05,0x04,0x03,0x02,0x01,
		0x18,0x17,0x16,0x15,0x14,0x13,0x12,0x11,
		0x28,0x27,0x26,0x25,0x24,0x23,0x22,0x21,
		0x44,0x33,0x22,0x11, 0x66,0x55, 0x04,0x01,
		0x38,0x37,0x36,0x35,0x34,0x33,0x32,0x31,
		0x48,0x47,0x46,0x45,0x44,0x43,0x42,0x41,
		0x58,0x57,0x56,0x55,0x54,0x53,0x52,0x51,
		0x68,0x67,0x66,0x65,0x64,0x63,0x62,0x61,
		0x78,0x77,0x76,0x75,0x74,0x73,0x72,0x71,
		0x40,0x30,0x20,0x10};
	TestTrue(TEXT("Result bytes match the server golden fixture"),
		Encoded == ExpectedResult);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillBookWireRoundTripTest,
	"GameProtocol.Skill.BookWireRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillBookWireRoundTripTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	std::vector<std::uint8_t> Encoded;
	const mmo::RequestId RequestId{0x0102030405060708ULL};
	const std::uint64_t Fingerprint = 0x1112131415161718ULL;
	TestTrue(TEXT("Skill book request encodes"),
		mmo::skill_wire::EncodeSkillBookRequest(RequestId, Fingerprint, Encoded));
	const std::vector<std::uint8_t> ExpectedRequest = {
		0x01,0x00, 0x08,0x07,0x06,0x05,0x04,0x03,0x02,0x01,
		0x18,0x17,0x16,0x15,0x14,0x13,0x12,0x11};
	TestTrue(TEXT("Skill book request matches the server golden fixture"),
		Encoded == ExpectedRequest);
	mmo::RequestId DecodedRequestId;
	std::uint64_t DecodedFingerprint = 0;
	TestTrue(TEXT("Skill book request decodes"),
		mmo::skill_wire::DecodeSkillBookRequest(
			Encoded, DecodedRequestId, DecodedFingerprint));
	TestEqual(TEXT("Skill book request id round trips"),
		DecodedRequestId.value, RequestId.value);
	TestEqual(TEXT("Catalog fingerprint round trips"),
		DecodedFingerprint, Fingerprint);

	mmo::skill_wire::SkillBookWireResult Result;
	Result.code = mmo::skill_wire::SkillBookResultCode::Success;
	Result.request_id = RequestId;
	Result.catalog_fingerprint = Fingerprint;
	Result.character_id = mmo::CharacterId{2001};
	Result.caster_entity_id = mmo::EntityId{3001};
	Result.skill_book_revision = 1;
	Result.cooldown_revision = 1;
	Result.server_timestamp_ms = 10'000;
	Result.global_ready_at_ms = 11'500;
	Result.remaining_skill_energy = 80;
	Result.learned_skills.push_back({mmo::SkillId{11102}, 1, 9'000});
	Result.cooldowns.push_back({mmo::SkillId{11102}, mmo::CooldownGroupId{},
		1, 1, 10'000, 0});
	TestTrue(TEXT("Skill book result encodes"),
		mmo::skill_wire::EncodeSkillBookResult(Result, Encoded));
	TestEqual(TEXT("Skill book result has stable variable size"),
		static_cast<int32>(Encoded.size()),
		static_cast<int32>(mmo::skill_wire::SkillBookResultHeaderBytes
			+ mmo::skill_wire::LearnedSkillEntryBytes
			+ mmo::skill_wire::SkillCooldownEntryBytes));
	mmo::skill_wire::SkillBookWireResult Decoded;
	Decoded.synthetic_failure = true;
	TestTrue(TEXT("Skill book result decodes"),
		mmo::skill_wire::DecodeSkillBookResult(Encoded, Decoded));
	TestFalse(TEXT("Synthetic failures are never decoded from the wire"),
		Decoded.synthetic_failure);
	TestEqual(TEXT("Sample skill round trips"),
		Decoded.learned_skills[0].skill_id.value, static_cast<std::uint32_t>(11102));
	TestEqual(TEXT("Global recovery round trips"), Decoded.global_ready_at_ms,
		static_cast<mmo::TimestampMs>(11'500));
	TestEqual(TEXT("Skill energy round trips"), Decoded.remaining_skill_energy, 80);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillBookWireValidationTest,
	"GameProtocol.Skill.BookWireValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillBookWireValidationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	std::vector<std::uint8_t> Encoded;
	TestFalse(TEXT("Zero request id is rejected"),
		mmo::skill_wire::EncodeSkillBookRequest({}, 1, Encoded));
	TestFalse(TEXT("Zero fingerprint is rejected"),
		mmo::skill_wire::EncodeSkillBookRequest(mmo::RequestId{1}, 0, Encoded));

	mmo::skill_wire::SkillBookWireResult Result;
	Result.code = mmo::skill_wire::SkillBookResultCode::Success;
	Result.request_id = mmo::RequestId{1};
	Result.catalog_fingerprint = 2;
	Result.character_id = mmo::CharacterId{3};
	Result.caster_entity_id = mmo::EntityId{4};
	Result.skill_book_revision = 1;
	Result.cooldown_revision = 1;
	Result.remaining_skill_energy = 10;
	Result.learned_skills.push_back({mmo::SkillId{11102}, 1, 0});
	Result.cooldowns.push_back({mmo::SkillId{99999}, {}, 1, 1, 0, 0});
	TestFalse(TEXT("Cooldown for an unlearned skill is rejected"),
		mmo::skill_wire::EncodeSkillBookResult(Result, Encoded));
	Result.cooldowns[0].skill_id = mmo::SkillId{11102};
	TestTrue(TEXT("Valid complete snapshot encodes"),
		mmo::skill_wire::EncodeSkillBookResult(Result, Encoded));
	Encoded.pop_back();
	mmo::skill_wire::SkillBookWireResult Decoded;
	TestFalse(TEXT("Truncated variable snapshot is rejected"),
		mmo::skill_wire::DecodeSkillBookResult(Encoded, Decoded));

	mmo::skill_wire::SkillBookWireResult Rejected;
	Rejected.code = mmo::skill_wire::SkillBookResultCode::CatalogMismatch;
	Rejected.request_id = mmo::RequestId{8};
	Rejected.catalog_fingerprint = 9;
	TestTrue(TEXT("Catalog mismatch returns a decodable rejection"),
		mmo::skill_wire::EncodeSkillBookResult(Rejected, Encoded));
	TestTrue(TEXT("Catalog mismatch rejection decodes"),
		mmo::skill_wire::DecodeSkillBookResult(Encoded, Decoded));
	TestEqual(TEXT("Catalog mismatch reason round trips"),
		static_cast<uint8>(Decoded.code),
		static_cast<uint8>(mmo::skill_wire::SkillBookResultCode::CatalogMismatch));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillBookMutationWireRoundTripTest,
	"GameProtocol.Skill.BookMutationWireRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillBookMutationWireRoundTripTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	mmo::skill_wire::SkillBookMutationWireRequest Request;
	Request.operation = mmo::skill_wire::SkillBookMutationOperation::Upgrade;
	Request.request_id = mmo::RequestId{0x0102030405060708ULL};
	Request.catalog_fingerprint = 0x1112131415161718ULL;
	Request.expected_skill_book_revision = 0x2122232425262728ULL;
	Request.skill_id = mmo::SkillId{0x11223344U};
	Request.expected_current_level = 0x5566U;

	std::vector<std::uint8_t> Encoded;
	TestTrue(TEXT("Skill-book mutation request encodes"),
		mmo::skill_wire::EncodeSkillBookMutationRequest(Request, Encoded));
	const std::vector<std::uint8_t> ExpectedRequest = {
		0x01,0x00, 0x02,0x00,
		0x08,0x07,0x06,0x05,0x04,0x03,0x02,0x01,
		0x18,0x17,0x16,0x15,0x14,0x13,0x12,0x11,
		0x28,0x27,0x26,0x25,0x24,0x23,0x22,0x21,
		0x44,0x33,0x22,0x11, 0x66,0x55, 0x00,0x00};
	TestTrue(TEXT("Mutation request matches the server golden fixture"),
		Encoded == ExpectedRequest);

	mmo::skill_wire::SkillBookMutationWireRequest DecodedRequest;
	TestTrue(TEXT("Skill-book mutation request decodes"),
		mmo::skill_wire::DecodeSkillBookMutationRequest(Encoded, DecodedRequest));
	TestEqual(TEXT("Mutation operation round trips"),
		static_cast<uint8>(DecodedRequest.operation),
		static_cast<uint8>(mmo::skill_wire::SkillBookMutationOperation::Upgrade));
	TestEqual(TEXT("Expected skill-book revision round trips"),
		DecodedRequest.expected_skill_book_revision,
		static_cast<std::uint64_t>(0x2122232425262728ULL));
	TestEqual(TEXT("Expected current level round trips"),
		DecodedRequest.expected_current_level, static_cast<std::uint16_t>(0x5566U));

	mmo::skill_wire::SkillBookMutationWireResult Result;
	Result.code = mmo::skill_wire::SkillBookMutationResultCode::Success;
	Result.operation = Request.operation;
	Result.request_id = Request.request_id;
	Result.catalog_fingerprint = Request.catalog_fingerprint;
	Result.authoritative_skill_book_revision = Request.expected_skill_book_revision;
	Result.skill_id = Request.skill_id;
	Result.result_level = Request.expected_current_level;
	Result.learned_at_ms = 0x3132333435363738LL;
	Result.server_timestamp_ms = 0x4142434445464748LL;
	TestTrue(TEXT("Skill-book mutation result encodes"),
		mmo::skill_wire::EncodeSkillBookMutationResult(Result, Encoded));
	const std::vector<std::uint8_t> ExpectedResult = {
		0x01,0x00, 0x00,0x02, 0x00,0x00,
		0x08,0x07,0x06,0x05,0x04,0x03,0x02,0x01,
		0x18,0x17,0x16,0x15,0x14,0x13,0x12,0x11,
		0x28,0x27,0x26,0x25,0x24,0x23,0x22,0x21,
		0x44,0x33,0x22,0x11, 0x66,0x55, 0x00,0x00,
		0x38,0x37,0x36,0x35,0x34,0x33,0x32,0x31,
		0x48,0x47,0x46,0x45,0x44,0x43,0x42,0x41};
	TestTrue(TEXT("Mutation result matches the server golden fixture"),
		Encoded == ExpectedResult);

	mmo::skill_wire::SkillBookMutationWireResult DecodedResult;
	DecodedResult.synthetic_failure = true;
	TestTrue(TEXT("Skill-book mutation result decodes"),
		mmo::skill_wire::DecodeSkillBookMutationResult(Encoded, DecodedResult));
	TestFalse(TEXT("Synthetic mutation failures are never decoded from the wire"),
		DecodedResult.synthetic_failure);
	TestEqual(TEXT("Authoritative mutation revision round trips"),
		DecodedResult.authoritative_skill_book_revision,
		Request.expected_skill_book_revision);
	TestEqual(TEXT("Mutation learned timestamp round trips"),
		DecodedResult.learned_at_ms, Result.learned_at_ms);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOSkillBookMutationWireValidationTest,
	"GameProtocol.Skill.BookMutationWireValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOSkillBookMutationWireValidationTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	std::vector<std::uint8_t> Encoded;
	mmo::skill_wire::SkillBookMutationWireRequest Request;
	Request.request_id = mmo::RequestId{31};
	Request.catalog_fingerprint = 32;
	Request.expected_skill_book_revision = 7;
	Request.skill_id = mmo::SkillId{11102};
	Request.operation = mmo::skill_wire::SkillBookMutationOperation::Learn;
	TestTrue(TEXT("Learn accepts a zero current level"),
		mmo::skill_wire::EncodeSkillBookMutationRequest(Request, Encoded));
	Encoded[3] = 1;
	mmo::skill_wire::SkillBookMutationWireRequest DecodedRequest;
	TestFalse(TEXT("Mutation request rejects its header reserved byte"),
		mmo::skill_wire::DecodeSkillBookMutationRequest(Encoded, DecodedRequest));
	TestTrue(TEXT("Mutation request re-encodes"),
		mmo::skill_wire::EncodeSkillBookMutationRequest(Request, Encoded));
	Encoded[34] = 1;
	TestFalse(TEXT("Mutation request rejects its trailing reserved field"),
		mmo::skill_wire::DecodeSkillBookMutationRequest(Encoded, DecodedRequest));

	Request.expected_current_level = 1;
	TestFalse(TEXT("Learn rejects a nonzero current level"),
		mmo::skill_wire::EncodeSkillBookMutationRequest(Request, Encoded));
	Request.operation = mmo::skill_wire::SkillBookMutationOperation::Upgrade;
	TestTrue(TEXT("Upgrade accepts a nonzero current level"),
		mmo::skill_wire::EncodeSkillBookMutationRequest(Request, Encoded));
	Request.expected_current_level = 0;
	TestFalse(TEXT("Upgrade rejects a zero current level"),
		mmo::skill_wire::EncodeSkillBookMutationRequest(Request, Encoded));

	mmo::skill_wire::SkillBookMutationWireResult Result;
	Result.code = mmo::skill_wire::SkillBookMutationResultCode::Success;
	Result.operation = mmo::skill_wire::SkillBookMutationOperation::Upgrade;
	Result.request_id = mmo::RequestId{31};
	Result.catalog_fingerprint = 32;
	Result.authoritative_skill_book_revision = 8;
	Result.skill_id = mmo::SkillId{11102};
	Result.result_level = 2;
	Result.learned_at_ms = 90'000;
	Result.server_timestamp_ms = 100'000;
	TestTrue(TEXT("Valid mutation result encodes"),
		mmo::skill_wire::EncodeSkillBookMutationResult(Result, Encoded));
	Encoded[4] = 1;
	mmo::skill_wire::SkillBookMutationWireResult DecodedResult;
	TestFalse(TEXT("Mutation result rejects its header reserved field"),
		mmo::skill_wire::DecodeSkillBookMutationResult(Encoded, DecodedResult));
	TestTrue(TEXT("Mutation result re-encodes"),
		mmo::skill_wire::EncodeSkillBookMutationResult(Result, Encoded));
	Encoded[36] = 1;
	TestFalse(TEXT("Mutation result rejects its level reserved field"),
		mmo::skill_wire::DecodeSkillBookMutationResult(Encoded, DecodedResult));

	Result.authoritative_skill_book_revision = 0;
	TestFalse(TEXT("A successful mutation requires an authoritative revision"),
		mmo::skill_wire::EncodeSkillBookMutationResult(Result, Encoded));
	Result.authoritative_skill_book_revision = 8;
	Result.learned_at_ms = 0;
	TestTrue(TEXT("An upgraded legacy skill may retain a zero learned timestamp"),
		mmo::skill_wire::EncodeSkillBookMutationResult(Result, Encoded));
	Result.result_level = 0;
	Result.learned_at_ms = 90'000;
	TestFalse(TEXT("A zero result level cannot carry a learned timestamp"),
		mmo::skill_wire::EncodeSkillBookMutationResult(Result, Encoded));

	TestEqual(TEXT("Maximum-level failure has a stable wire code"),
		static_cast<uint8>(
			mmo::skill_wire::SkillBookMutationResultCode::MaximumLevelReached),
		static_cast<uint8>(13));
	TestEqual(TEXT("Prerequisite failure has a stable wire code"),
		static_cast<uint8>(
			mmo::skill_wire::SkillBookMutationResultCode::PrerequisiteNotMet),
		static_cast<uint8>(14));
	TestEqual(TEXT("Cost failure has a stable wire code"),
		static_cast<uint8>(
			mmo::skill_wire::SkillBookMutationResultCode::InsufficientCost),
		static_cast<uint8>(15));
	TestTrue(TEXT("Success requires an authoritative skill-book resync"),
		mmo::skill_wire::RequiresAuthoritativeSkillBookResync(
			mmo::skill_wire::SkillBookMutationResultCode::Success));
	TestTrue(TEXT("Revision conflicts require an authoritative skill-book resync"),
		mmo::skill_wire::RequiresAuthoritativeSkillBookResync(
			mmo::skill_wire::SkillBookMutationResultCode::RevisionConflict));
	TestTrue(TEXT("Persistence failures require an authoritative skill-book resync"),
		mmo::skill_wire::RequiresAuthoritativeSkillBookResync(
			mmo::skill_wire::SkillBookMutationResultCode::PersistenceFailed));
	TestFalse(TEXT("Confirmed data rejection does not require a skill-book resync"),
		mmo::skill_wire::RequiresAuthoritativeSkillBookResync(
			mmo::skill_wire::SkillBookMutationResultCode::DataNotConfirmed));
	return true;
}

#endif
