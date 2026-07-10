#include "MMO/Domain/MMOTypes.h"
#include "MMO/Domain/MmoWireProtocol.h"

#include "Misc/AutomationTest.h"

#include <type_traits>
#include <utility>
#include <vector>

#if WITH_DEV_AUTOMATION_TESTS

static_assert(mmo::DomainSchemaVersion == 1);
static_assert(mmo::DomainProtocolSchemaVersion == 1);
static_assert(std::is_same_v<decltype(mmo::InventorySlotState{}.item_instance_id), mmo::ItemInstanceId>);
static_assert(std::is_same_v<decltype(mmo::EquippedItemState{}.item_instance_id), mmo::ItemInstanceId>);

template <typename T, typename = void>
struct TMMOHasCommandContext : std::false_type
{
};

template <typename T>
struct TMMOHasCommandContext<T, std::void_t<decltype(std::declval<T>().context)>> : std::true_type
{
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMODomainMirrorTest,
	"GameProtocol.MMO.DomainMirror",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMODomainMirrorTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Domain schema version is shared"), mmo::DomainSchemaVersion, static_cast<uint32>(1));
	TestEqual(TEXT("Domain protocol schema is distinct from the legacy build version"),
		mmo::DomainProtocolSchemaVersion, static_cast<uint32>(1));
	TestTrue(TEXT("Character inventory and account inventory are distinct types"),
		!std::is_same_v<mmo::CharacterInventoryState, mmo::AccountInventoryState>);
	TestTrue(TEXT("Equipment stores an item instance reference, not an embedded copy"),
		std::is_same_v<decltype(mmo::EquippedItemState{}.item_instance_id), mmo::ItemInstanceId>);
	TestTrue(TEXT("Client equip payload contains intent only"),
		!TMMOHasCommandContext<mmo::EquipItemCommand>::value);

	const mmo::EquipItemCommand EquipRequest{
		mmo::ItemInstanceId{0x0102030405060708ull},
		mmo::EquipmentSlot::MainHand};
	std::vector<std::uint8_t> EncodedEquip;
	TestTrue(TEXT("Equip payload encodes"), mmo::wire::EncodeEquipItemRequest(EquipRequest, EncodedEquip));
	TestTrue(TEXT("Equip payload uses canonical little-endian bytes"), EncodedEquip == std::vector<std::uint8_t>{
		0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x11});
	mmo::EquipItemCommand DecodedEquip{};
	TestTrue(TEXT("Equip payload decodes"), mmo::wire::DecodeEquipItemRequest(
		std::span<const std::uint8_t>(EncodedEquip.data(), EncodedEquip.size()), DecodedEquip)
		== mmo::wire::DecodeStatus::Success);
	TestTrue(TEXT("Equip payload round-trips the item instance"),
		DecodedEquip.item_instance_id == EquipRequest.item_instance_id);

	std::vector<std::uint8_t> EncodedEnvelope;
	TestTrue(TEXT("Request envelope encodes"), mmo::wire::EncodeRequestEnvelope(
		mmo::RequestId{77},
		std::span<const std::uint8_t>(EncodedEquip.data(), EncodedEquip.size()),
		EncodedEnvelope));
	mmo::RequestId DecodedRequestId{};
	std::span<const std::uint8_t> DecodedIntent;
	TestTrue(TEXT("Request envelope decodes"), mmo::wire::DecodeRequestEnvelope(
		std::span<const std::uint8_t>(EncodedEnvelope.data(), EncodedEnvelope.size()),
		DecodedRequestId,
		DecodedIntent) == mmo::wire::DecodeStatus::Success);
	TestTrue(TEXT("Request envelope preserves request id and intent"),
		DecodedRequestId == mmo::RequestId{77}
			&& std::vector<std::uint8_t>(DecodedIntent.begin(), DecodedIntent.end()) == EncodedEquip);

	std::vector<std::uint8_t> TruncatedEquip = EncodedEquip;
	TruncatedEquip.pop_back();
	TestTrue(TEXT("Truncated equip payload is rejected"), mmo::wire::DecodeEquipItemRequest(
		std::span<const std::uint8_t>(TruncatedEquip.data(), TruncatedEquip.size()), DecodedEquip)
		== mmo::wire::DecodeStatus::Truncated);

	mmo::CharacterBootstrapResult FailureResult{};
	FailureResult.request_id = mmo::RequestId{44};
	FailureResult.code = mmo::ResultCode::InvalidRequest;
	FailureResult.reason_key = "invalid_request";
	std::vector<std::uint8_t> EncodedFailure;
	TestTrue(TEXT("Bootstrap result encodes"),
		mmo::wire::EncodeCharacterBootstrapResult(FailureResult, EncodedFailure));
	mmo::CharacterBootstrapResult DecodedFailure{};
	TestTrue(TEXT("Bootstrap result decodes"), mmo::wire::DecodeCharacterBootstrapResult(
		std::span<const std::uint8_t>(EncodedFailure.data(), EncodedFailure.size()), DecodedFailure)
		== mmo::wire::DecodeStatus::Success);
	TestTrue(TEXT("Bootstrap failure keeps its request id and reason"),
		DecodedFailure.request_id == FailureResult.request_id
			&& DecodedFailure.reason_key == FailureResult.reason_key
			&& !DecodedFailure.snapshot.has_value());

	mmo::CharacterBootstrapSnapshot Snapshot{};
	Snapshot.account_id = mmo::AccountId{1001};
	Snapshot.character_id = mmo::CharacterId{2001};
	Snapshot.entity_id = mmo::EntityId{3001};
	Snapshot.character_name = "Aster";
	Snapshot.level = 12;
	Snapshot.item_registry.account_id = Snapshot.account_id;
	mmo::ItemInstance Item{};
	Item.instance_id = mmo::ItemInstanceId{7001};
	Item.definition_id = mmo::ItemId{601};
	Item.owner_account_id = Snapshot.account_id;
	Item.owner_character_id = Snapshot.character_id;
	Item.quantity = 1;
	Item.rolled_modifiers.push_back({
		mmo::AttributeType::PhysicalAttack, mmo::ModifierOperation::AddFlat, 12.0});
	Item.embedded_gems.push_back({mmo::SocketColor::Red, 2});
	Item.crafted_by_name = "Smith";
	Snapshot.item_registry.instances.push_back(Item);
	Snapshot.inventory.character_id = Snapshot.character_id;
	Snapshot.inventory.containers.push_back({
		mmo::InventoryContainerId{8001},
		mmo::CharacterInventoryContainerKind::Backpack,
		{}, 150, 0,
		{{3, Item.instance_id}}});
	Snapshot.equipment.character_id = Snapshot.character_id;
	mmo::CharacterBootstrapResult SnapshotResult{};
	SnapshotResult.request_id = mmo::RequestId{45};
	SnapshotResult.code = mmo::ResultCode::Success;
	SnapshotResult.snapshot = Snapshot;
	std::vector<std::uint8_t> EncodedSnapshot;
	TestTrue(TEXT("Complete bootstrap snapshot encodes"),
		mmo::wire::EncodeCharacterBootstrapResult(SnapshotResult, EncodedSnapshot));
	mmo::CharacterBootstrapResult DecodedSnapshot{};
	TestTrue(TEXT("Complete bootstrap snapshot decodes"),
		mmo::wire::DecodeCharacterBootstrapResult(
			std::span<const std::uint8_t>(EncodedSnapshot.data(), EncodedSnapshot.size()),
			DecodedSnapshot) == mmo::wire::DecodeStatus::Success);
	TestTrue(TEXT("Bootstrap preserves instance modifiers, gems, crafter, and placement"),
		DecodedSnapshot.succeeded()
			&& DecodedSnapshot.snapshot->item_registry.instances.size() == 1
			&& DecodedSnapshot.snapshot->item_registry.instances[0].rolled_modifiers.size() == 1
			&& DecodedSnapshot.snapshot->item_registry.instances[0].embedded_gems.size() == 1
			&& DecodedSnapshot.snapshot->item_registry.instances[0].crafted_by_name == "Smith"
			&& DecodedSnapshot.snapshot->inventory.containers[0].slots[0].slot_index == 3);

	mmo::EquipItemResult EquipResult{};
	EquipResult.request_id = mmo::RequestId{78};
	EquipResult.code = mmo::ItemCommandResultCode::Success;
	EquipResult.character_revision = 10;
	EquipResult.item_registry_revision = 11;
	EquipResult.inventory_revision = 12;
	EquipResult.equipment_revision = 13;
	EquipResult.equipped_item_instance_id = EquipRequest.item_instance_id;
	EquipResult.source_container_id = mmo::InventoryContainerId{500};
	EquipResult.source_slot_index = 4;
	EquipResult.equipped_slot = mmo::EquipmentSlot::MainHand;
	std::vector<std::uint8_t> EncodedEquipResult;
	TestTrue(TEXT("Equip result encodes"),
		mmo::wire::EncodeEquipItemResult(EquipResult, EncodedEquipResult));
	mmo::EquipItemResult DecodedEquipResult{};
	TestTrue(TEXT("Equip result decodes"), mmo::wire::DecodeEquipItemResult(
		std::span<const std::uint8_t>(EncodedEquipResult.data(), EncodedEquipResult.size()),
		DecodedEquipResult) == mmo::wire::DecodeStatus::Success);
	TestTrue(TEXT("Equip result round-trips authoritative placement and revisions"),
		DecodedEquipResult.equipped_item_instance_id == EquipResult.equipped_item_instance_id
			&& DecodedEquipResult.equipment_revision == EquipResult.equipment_revision
			&& DecodedEquipResult.source_slot_index == EquipResult.source_slot_index);

	mmo::ItemInstanceIdGenerator IdGenerator{3000};
	const mmo::ItemInstanceId FirstId = IdGenerator.generateAtUnixMicroseconds(
		mmo::ItemInstanceIdEpochUnixMicroseconds + 100);
	const mmo::ItemInstanceId SecondId = IdGenerator.generateAtUnixMicroseconds(
		mmo::ItemInstanceIdEpochUnixMicroseconds + 100);
	TestTrue(TEXT("Item id generator is monotonic within one wall-clock microsecond"),
		SecondId.value > FirstId.value);

	return true;
}

#endif
