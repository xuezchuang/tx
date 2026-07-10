#include "MMO/MMOClientStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	UMMOClientStateSubsystem* MakeClientStateSubsystem()
	{
		UGameInstance* GameInstance = NewObject<UGameInstance>();
		return NewObject<UMMOClientStateSubsystem>(GameInstance);
	}

	mmo::CharacterBootstrapResult MakeClientBootstrap()
	{
		mmo::CharacterBootstrapSnapshot Snapshot;
		Snapshot.account_id = mmo::AccountId{1001};
		Snapshot.character_id = mmo::CharacterId{2001};
		Snapshot.entity_id = mmo::EntityId{3001};
		Snapshot.character_name = "ClientHero";
		Snapshot.level = 18;
		Snapshot.experience = 4567;
		Snapshot.gold = 890;
		Snapshot.diamonds = 12;
		Snapshot.character_revision = 1;
		Snapshot.item_registry.account_id = Snapshot.account_id;
		Snapshot.item_registry.revision = 1;

		mmo::ItemInstance BackpackItem;
		BackpackItem.instance_id = mmo::ItemInstanceId{7001};
		BackpackItem.definition_id = mmo::ItemId{601};
		BackpackItem.owner_account_id = Snapshot.account_id;
		BackpackItem.owner_character_id = Snapshot.character_id;
		BackpackItem.quantity = 3;
		BackpackItem.rolled_modifiers.push_back({
			mmo::AttributeType::MaxHealth, mmo::ModifierOperation::AddFlat, 25.0});

		mmo::ItemInstance EquippedItem;
		EquippedItem.instance_id = mmo::ItemInstanceId{7002};
		EquippedItem.definition_id = mmo::ItemId{602};
		EquippedItem.owner_account_id = Snapshot.account_id;
		EquippedItem.owner_character_id = Snapshot.character_id;
		EquippedItem.quantity = 1;
		EquippedItem.rolled_modifiers.push_back({
			mmo::AttributeType::PhysicalAttack, mmo::ModifierOperation::AddFlat, 12.0});
		Snapshot.item_registry.instances = {BackpackItem, EquippedItem};

		Snapshot.inventory.character_id = Snapshot.character_id;
		Snapshot.inventory.revision = 1;
		Snapshot.inventory.containers.push_back({
			mmo::InventoryContainerId{8001},
			mmo::CharacterInventoryContainerKind::Backpack,
			{}, 20, 1,
			{{4, BackpackItem.instance_id}}});
		Snapshot.equipment.character_id = Snapshot.character_id;
		Snapshot.equipment.revision = 1;
		Snapshot.equipment.equipped_items.push_back({
			mmo::EquipmentSlot::MainHand, EquippedItem.instance_id});

		mmo::CharacterBootstrapResult Result;
		Result.request_id = mmo::RequestId{77};
		Result.code = mmo::ResultCode::Success;
		Result.snapshot = MoveTemp(Snapshot);
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientStateBootstrapTest,
	"GameCore.MMO.ClientState.Bootstrap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientStateBootstrapTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOClientStateSubsystem* State = MakeClientStateSubsystem();
	FString Error;
	TestTrue(TEXT("Authoritative bootstrap applies"), State->ApplyCharacterBootstrap(MakeClientBootstrap(), Error));
	TestTrue(TEXT("Client state becomes authoritative"), State->HasAuthoritativeState());

	const FMMOClientCharacterStateView View = State->GetStateView();
	TestEqual(TEXT("Character level projects"), View.Character.Level, 18);
	TestEqual(TEXT("Wallet gold projects"), View.Character.Gold, static_cast<int64>(890));
	TestEqual(TEXT("All item instances remain available"), View.ItemInstances.Num(), 2);
	TestEqual(TEXT("Inventory placement remains instance-aware"),
		View.InventoryContainers[0].Slots[0].ItemInstanceId, static_cast<int64>(7001));
	TestEqual(TEXT("Equipment placement remains instance-aware"),
		View.EquippedItems[0].ItemInstanceId, static_cast<int64>(7002));

	FMMOClientItemInstance Item;
	TestTrue(TEXT("Item index resolves by instance id"), State->FindItemInstance(7001, Item));
	TestEqual(TEXT("Item quantity is preserved"), Item.Quantity, 3);
	TestEqual(TEXT("Rolled modifier is preserved"), Item.RolledModifiers.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientStateEquipDeltaTest,
	"GameCore.MMO.ClientState.EquipDelta",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientStateEquipDeltaTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UMMOClientStateSubsystem* State = MakeClientStateSubsystem();
	FString Error;
	TestTrue(TEXT("Bootstrap applies before equip"), State->ApplyCharacterBootstrap(MakeClientBootstrap(), Error));

	mmo::EquipItemResult Equip;
	Equip.request_id = mmo::RequestId{78};
	Equip.code = mmo::ItemCommandResultCode::Success;
	Equip.character_revision = 2;
	Equip.item_registry_revision = 2;
	Equip.inventory_revision = 2;
	Equip.equipment_revision = 2;
	Equip.equipped_item_instance_id = mmo::ItemInstanceId{7001};
	Equip.displaced_item_instance_id = mmo::ItemInstanceId{7002};
	Equip.source_container_id = mmo::InventoryContainerId{8001};
	Equip.source_slot_index = 4;
	Equip.equipped_slot = mmo::EquipmentSlot::MainHand;
	TestTrue(TEXT("Validated equip delta applies"), State->ApplyEquipItemResult(Equip, Error));

	FMMOClientEquippedItem Equipped;
	TestTrue(TEXT("Equipped slot remains queryable"),
		State->FindEquippedItem(EMMOClientEquipmentSlot::MainHand, Equipped));
	TestEqual(TEXT("Requested item moves to equipment"), Equipped.ItemInstanceId, static_cast<int64>(7001));
	FMMOClientInventorySlot Slot;
	int64 ContainerId = 0;
	TestTrue(TEXT("Displaced item returns to the source slot"),
		State->FindInventorySlotByItem(7002, Slot, ContainerId));
	TestEqual(TEXT("Displaced item returns to the exact source container"), ContainerId, static_cast<int64>(8001));
	TestEqual(TEXT("Displaced item returns to the exact source slot"), Slot.SlotIndex, 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientStateRejectsInvalidTopologyTest,
	"GameCore.MMO.ClientState.RejectsInvalidTopology",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientStateRejectsInvalidTopologyTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	mmo::CharacterBootstrapResult Result = MakeClientBootstrap();
	Result.snapshot->inventory.containers[0].slots.push_back({5, mmo::ItemInstanceId{7002}});
	UMMOClientStateSubsystem* State = MakeClientStateSubsystem();
	FString Error;
	TestFalse(TEXT("Double-placed item is rejected"), State->ApplyCharacterBootstrap(Result, Error));
	TestEqual(TEXT("Rejected state is not partially committed"), State->HasAuthoritativeState(), false);
	TestEqual(TEXT("Rejection has a stable reason"), Error, FString(TEXT("bootstrap_identity_or_topology_invalid")));
	return true;
}

#endif
