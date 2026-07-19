#include "MMO/MMOClientSocialStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientIntentSubsystem.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientViewModelLibrary.h"
#include "Tests/MMOClientTestCommandAdapter.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientSocialStateTest,
	"GameClient.MMO.Social.PartyAndFriends",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientSocialStateTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UMMOClientSocialStateSubsystem* State =
		NewObject<UMMOClientSocialStateSubsystem>(GameInstance);
	FString Error;

	FMMOClientPartyState Party;
	Party.PartyId = 1001;
	Party.LeaderCharacterId = 2001;
	Party.MaximumMembers = 5;
	Party.LootRule = EMMOClientPartyLootRule::RoundRobin;
	Party.Revision = 3;
	FMMOClientPartyMember Leader;
	Leader.CharacterId = 2001;
	Leader.EntityId = 3001;
	Leader.DisplayName = TEXT("Leader");
	Leader.Level = 20;
	Leader.Role = EMMOClientPartyMemberRole::Leader;
	Leader.Presence = EMMOClientPartyMemberPresence::InWorld;
	Leader.HealthFraction = 0.8f;
	Leader.PrimaryResourceFraction = 0.5f;
	Leader.Revision = 1;
	FMMOClientPartyMember Member = Leader;
	Member.CharacterId = 2002;
	Member.EntityId = 3002;
	Member.DisplayName = TEXT("Member");
	Member.Role = EMMOClientPartyMemberRole::Member;
	Party.Members = {Leader, Member};
	TestTrue(TEXT("Party snapshot applies"), State->ApplyPartySnapshot(Party, Error));
	FMMOClientPartyMember FoundMember;
	TestTrue(TEXT("Party member is queryable"), State->FindPartyMember(2002, FoundMember));
	TestEqual(TEXT("Party resource projection is retained"),
		FoundMember.PrimaryResourceFraction, 0.5f);

	FMMOClientPartyState InvalidParty = Party;
	InvalidParty.Revision = 4;
	InvalidParty.Members[1].Role = EMMOClientPartyMemberRole::Leader;
	TestFalse(TEXT("Duplicate party leader is rejected"),
		State->ApplyPartySnapshot(InvalidParty, Error));
	TestEqual(TEXT("Rejected party does not replace revision"),
		State->GetParty().Revision, static_cast<int64>(3));

	FMMOClientPartyInvite Invite;
	Invite.InviteId = 5001;
	Invite.PartyId = 1001;
	Invite.InviterCharacterId = 2001;
	Invite.InviterName = TEXT("Leader");
	Invite.InviteeCharacterId = 2003;
	Invite.CreatedAtMs = 10'000;
	Invite.ExpiresAtMs = 20'000;
	TestTrue(TEXT("Party invite list applies"), State->ApplyPartyInvites({Invite}, Error));

	FMMOClientFriendListState Friends;
	Friends.OwnerCharacterId = 2001;
	Friends.Revision = 6;
	FMMOClientFriendEntry Friend;
	Friend.CharacterId = 2101;
	Friend.DisplayName = TEXT("Friend");
	Friend.Level = 18;
	Friend.Presence = EMMOClientSocialPresence::InWorld;
	Friend.LastOnlineAtMs = 11'000;
	Friend.Revision = 2;
	Friends.Friends.Add(Friend);
	Friends.BlockedCharacterIds.Add(2201);
	FMMOClientFriendRequest Request;
	Request.RequestId = 7001;
	Request.Direction = EMMOClientFriendRequestDirection::Incoming;
	Request.OtherCharacterId = 2301;
	Request.OtherDisplayName = TEXT("Applicant");
	Request.CreatedAtMs = 12'000;
	Request.ExpiresAtMs = 22'000;
	Friends.PendingRequests.Add(Request);
	TestTrue(TEXT("Friend list applies"), State->ApplyFriendListSnapshot(Friends, Error));
	FMMOClientFriendEntry FoundFriend;
	TestTrue(TEXT("Friend is queryable"), State->FindFriend(2101, FoundFriend));
	TestTrue(TEXT("Blocked character is queryable"), State->IsCharacterBlocked(2201));
	FMMOClientSocialPanelView SocialView;
	TestTrue(TEXT("Social panel view combines party and friend state"),
		UMMOClientViewModelLibrary::BuildSocialPanelView(State, 2001, SocialView));
	TestTrue(TEXT("Social panel exposes party membership"), SocialView.bInParty);
	TestTrue(TEXT("Social panel exposes friend list"), SocialView.bHasFriendList);

	FMMOClientFriendListState InvalidFriends = Friends;
	InvalidFriends.Revision = 7;
	InvalidFriends.BlockedCharacterIds.Add(2101);
	TestFalse(TEXT("Friend cannot also be blocked"),
		State->ApplyFriendListSnapshot(InvalidFriends, Error));
	TestEqual(TEXT("Rejected friend list preserves prior revision"),
		State->GetFriendList().Revision, static_cast<int64>(6));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientSocialIntentTest,
	"GameClient.MMO.Social.IntentValidation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientSocialIntentTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	GameInstance->AddToRoot();
	GameInstance->Init();
	UMMOClientStateSubsystem* ClientState = GameInstance->GetSubsystem<UMMOClientStateSubsystem>();
	UMMOClientSocialStateSubsystem* SocialState =
		GameInstance->GetSubsystem<UMMOClientSocialStateSubsystem>();
	UMMOClientIntentSubsystem* Intents = GameInstance->GetSubsystem<UMMOClientIntentSubsystem>();
	if (!TestNotNull(TEXT("Client state exists"), ClientState)
		|| !TestNotNull(TEXT("Social state exists"), SocialState)
		|| !TestNotNull(TEXT("Intent subsystem exists"), Intents))
	{
		GameInstance->Shutdown();
		GameInstance->RemoveFromRoot();
		return false;
	}

	mmo::CharacterBootstrapSnapshot Snapshot;
	Snapshot.account_id = mmo::AccountId{1001};
	Snapshot.character_id = mmo::CharacterId{2001};
	Snapshot.entity_id = mmo::EntityId{3001};
	Snapshot.character_name = "SocialHero";
	Snapshot.level = 20;
	Snapshot.character_revision = 1;
	Snapshot.item_registry.account_id = Snapshot.account_id;
	Snapshot.item_registry.revision = 1;
	Snapshot.inventory.character_id = Snapshot.character_id;
	Snapshot.inventory.revision = 1;
	Snapshot.equipment.character_id = Snapshot.character_id;
	Snapshot.equipment.revision = 1;
	mmo::CharacterBootstrapResult Bootstrap;
	Bootstrap.code = mmo::ResultCode::Success;
	Bootstrap.snapshot = MoveTemp(Snapshot);
	FString Error;
	if (!TestTrue(TEXT("Test command adapter registers"),
		MMOClientTestCommandAdapter::RegisterAll(GameInstance, Error)))
	{
		GameInstance->Shutdown();
		GameInstance->RemoveFromRoot();
		return false;
	}
	TestTrue(TEXT("Character bootstrap applies"),
		ClientState->ApplyCharacterBootstrap(Bootstrap, Error));

	FMMOClientPartyState Party;
	Party.PartyId = 1001;
	Party.LeaderCharacterId = 2001;
	Party.MaximumMembers = 5;
	Party.Revision = 1;
	FMMOClientPartyMember Leader;
	Leader.CharacterId = 2001;
	Leader.EntityId = 3001;
	Leader.DisplayName = TEXT("SocialHero");
	Leader.Level = 20;
	Leader.Role = EMMOClientPartyMemberRole::Leader;
	Leader.Presence = EMMOClientPartyMemberPresence::InWorld;
	Leader.HealthFraction = 1.0f;
	Leader.PrimaryResourceFraction = 1.0f;
	Leader.Revision = 1;
	FMMOClientPartyMember Member = Leader;
	Member.CharacterId = 2002;
	Member.EntityId = 3002;
	Member.DisplayName = TEXT("PartyMember");
	Member.Role = EMMOClientPartyMemberRole::Member;
	Party.Members = {Leader, Member};
	TestTrue(TEXT("Party applies"), SocialState->ApplyPartySnapshot(Party, Error));
	FMMOClientPartyInvite Invite;
	Invite.InviteId = 5001;
	Invite.InviterCharacterId = 2003;
	Invite.InviterName = TEXT("Inviter");
	Invite.InviteeCharacterId = 2001;
	Invite.CreatedAtMs = 10'000;
	Invite.ExpiresAtMs = 20'000;
	TestTrue(TEXT("Invite applies"), SocialState->ApplyPartyInvites({Invite}, Error));

	TestTrue(TEXT("Leader can invite another character"), Intents->RequestPartyAction(
		EMMOClientPartyAction::Invite, 2003, 0,
		EMMOClientPartyLootRule::Personal, 0, Error));
	TestTrue(TEXT("Leader can kick an existing non-leader"), Intents->RequestPartyAction(
		EMMOClientPartyAction::Kick, 2002, 0,
		EMMOClientPartyLootRule::Personal, 0, Error));
	TestFalse(TEXT("Unknown member cannot be promoted"), Intents->RequestPartyAction(
		EMMOClientPartyAction::PromoteLeader, 2999, 0,
		EMMOClientPartyLootRule::Personal, 0, Error));
	TestFalse(TEXT("Existing party member cannot accept another party invite"), Intents->RequestPartyAction(
		EMMOClientPartyAction::AcceptInvite, 0, 5001,
		EMMOClientPartyLootRule::Personal, 0, Error));
	TestTrue(TEXT("Known invite can be declined while already grouped"), Intents->RequestPartyAction(
		EMMOClientPartyAction::DeclineInvite, 0, 5001,
		EMMOClientPartyLootRule::Personal, 0, Error));

	FMMOClientFriendListState Friends;
	Friends.OwnerCharacterId = 2001;
	Friends.Revision = 1;
	FMMOClientFriendEntry Friend;
	Friend.CharacterId = 2101;
	Friend.DisplayName = TEXT("Friend");
	Friend.Level = 20;
	Friend.LastOnlineAtMs = 10'000;
	Friend.Revision = 1;
	Friends.Friends.Add(Friend);
	Friends.BlockedCharacterIds.Add(2201);
	FMMOClientFriendRequest FriendRequest;
	FriendRequest.RequestId = 7001;
	FriendRequest.Direction = EMMOClientFriendRequestDirection::Incoming;
	FriendRequest.OtherCharacterId = 2301;
	FriendRequest.OtherDisplayName = TEXT("Applicant");
	FriendRequest.CreatedAtMs = 10'000;
	FriendRequest.ExpiresAtMs = 20'000;
	Friends.PendingRequests.Add(FriendRequest);
	TestTrue(TEXT("Friend list applies"), SocialState->ApplyFriendListSnapshot(Friends, Error));
	TestTrue(TEXT("Existing friend can be removed"), Intents->RequestFriendAction(
		EMMOClientFriendAction::Remove, 2101, 0, Error));
	TestFalse(TEXT("Existing friend cannot be added twice"), Intents->RequestFriendAction(
		EMMOClientFriendAction::Add, 2101, 0, Error));
	TestTrue(TEXT("Blocked character can be unblocked"), Intents->RequestFriendAction(
		EMMOClientFriendAction::Unblock, 2201, 0, Error));
	TestTrue(TEXT("Known incoming request can be accepted"), Intents->RequestFriendAction(
		EMMOClientFriendAction::AcceptRequest, 2301, 7001, Error));

	GameInstance->Shutdown();
	GameInstance->RemoveFromRoot();
	return true;
}

#endif
