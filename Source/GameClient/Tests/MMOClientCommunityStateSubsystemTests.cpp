#include "MMO/MMOClientCommunityStateSubsystem.h"

#include "Engine/GameInstance.h"
#include "MMO/MMOClientIntentSubsystem.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientViewModelLibrary.h"
#include "MMO/MMOClientSocialStateSubsystem.h"
#include "Tests/MMOClientTestCommandAdapter.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMMOClientCommunityStateTest,
	"GameClient.MMO.Community.ChatAndGuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMMOClientCommunityStateTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	GameInstance->AddToRoot();
	GameInstance->Init();
	UMMOClientSocialStateSubsystem* Social =
		GameInstance->GetSubsystem<UMMOClientSocialStateSubsystem>();
	UMMOClientCommunityStateSubsystem* Community =
		GameInstance->GetSubsystem<UMMOClientCommunityStateSubsystem>();
	UMMOClientStateSubsystem* ClientState = GameInstance->GetSubsystem<UMMOClientStateSubsystem>();
	UMMOClientIntentSubsystem* Intents = GameInstance->GetSubsystem<UMMOClientIntentSubsystem>();
	if (!TestNotNull(TEXT("Social subsystem exists"), Social)
		|| !TestNotNull(TEXT("Community subsystem exists"), Community)
		|| !TestNotNull(TEXT("Client state exists"), ClientState)
		|| !TestNotNull(TEXT("Intent subsystem exists"), Intents))
	{
		GameInstance->Shutdown();
		GameInstance->RemoveFromRoot();
		return false;
	}

	FString Error;
	if (!TestTrue(TEXT("Test command adapter registers"),
		MMOClientTestCommandAdapter::RegisterAll(GameInstance, Error)))
	{
		GameInstance->Shutdown();
		GameInstance->RemoveFromRoot();
		return false;
	}
	mmo::CharacterBootstrapSnapshot Snapshot;
	Snapshot.account_id = mmo::AccountId{1001};
	Snapshot.character_id = mmo::CharacterId{2001};
	Snapshot.entity_id = mmo::EntityId{3001};
	Snapshot.character_name = "CommunityHero";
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
	TestTrue(TEXT("Character bootstrap fixture applies"),
		ClientState->ApplyCharacterBootstrap(Bootstrap, Error));

	FMMOClientFriendListState Friends;
	Friends.OwnerCharacterId = 2001;
	Friends.BlockedCharacterIds.Add(2201);
	Friends.Revision = 1;
	TestTrue(TEXT("Blocked list fixture applies"),
		Social->ApplyFriendListSnapshot(Friends, Error));

	FMMOClientChatChannelListState Channels;
	Channels.OwnerCharacterId = 2001;
	Channels.Revision = 1;
	FMMOClientChatChannelState WorldChannel;
	WorldChannel.ChannelId = 101;
	WorldChannel.Kind = EMMOClientChatChannelKind::World;
	WorldChannel.DisplayName = TEXT("World");
	WorldChannel.bJoined = true;
	WorldChannel.Revision = 1;
	FMMOClientChatChannelState GuildChannel = WorldChannel;
	GuildChannel.ChannelId = 102;
	GuildChannel.Kind = EMMOClientChatChannelKind::Guild;
	GuildChannel.DisplayName = TEXT("Guild");
	Channels.Channels = {WorldChannel, GuildChannel};
	TestTrue(TEXT("Chat channel snapshot applies"),
		Community->ApplyChatChannelSnapshot(Channels, Error));
	TestTrue(TEXT("Joined chat channel can become active"),
		Community->SetActiveChatChannel(101));
	TestTrue(TEXT("Joined world channel accepts send intent"),
		Intents->RequestChatAction(EMMOClientChatAction::Send, 101,
			EMMOClientChatChannelKind::World, 0, TEXT("hello"), Error));
	TestFalse(TEXT("System channel cannot be client-written"),
		Intents->RequestChatAction(EMMOClientChatAction::Send, 101,
			EMMOClientChatChannelKind::System, 0, TEXT("fake system"), Error));
	TestTrue(TEXT("Known joined channel accepts leave intent"),
		Intents->RequestChatAction(EMMOClientChatAction::LeaveChannel, 102,
			EMMOClientChatChannelKind::Guild, 0, TEXT(""), Error));

	FMMOClientChatMessage Message;
	Message.MessageId = 1001;
	Message.ChannelId = 101;
	Message.ChannelKind = EMMOClientChatChannelKind::World;
	Message.MessageKind = EMMOClientChatMessageKind::Text;
	Message.SenderCharacterId = 2101;
	Message.SenderEntityId = 3101;
	Message.SenderDisplayName = TEXT("Speaker");
	Message.Text = TEXT("hello world");
	Message.SentAtMs = 10'000;
	Message.ServerSequence = 1;
	TestTrue(TEXT("Ordered chat message applies"), Community->ApplyChatMessage(Message, Error));
	TestEqual(TEXT("Active channel retains message"),
		Community->GetChatMessages(101, 20).Num(), 1);
	TestFalse(TEXT("Duplicate chat message is rejected"),
		Community->ApplyChatMessage(Message, Error));

	Message.MessageId = 1002;
	Message.SenderCharacterId = 2201;
	Message.SenderDisplayName = TEXT("Blocked");
	Message.ServerSequence = 2;
	TestTrue(TEXT("Blocked sender message consumes sequence without surfacing"),
		Community->ApplyChatMessage(Message, Error));
	TestEqual(TEXT("Blocked sender is filtered from history"),
		Community->GetChatMessages(101, 20).Num(), 1);

	Message.MessageId = 1003;
	Message.ChannelId = 102;
	Message.ChannelKind = EMMOClientChatChannelKind::Guild;
	Message.SenderCharacterId = 2102;
	Message.SenderDisplayName = TEXT("Guildmate");
	Message.Text = TEXT("guild message");
	Message.ServerSequence = 1;
	TestTrue(TEXT("Inactive-channel message applies"),
		Community->ApplyChatMessage(Message, Error));
	FMMOClientChatChannelListState ChannelView = Community->GetChatChannels();
	const FMMOClientChatChannelState* GuildChannelView = ChannelView.Channels.FindByPredicate(
		[](const FMMOClientChatChannelState& Channel) { return Channel.ChannelId == 102; });
	TestNotNull(TEXT("Guild channel remains queryable"), GuildChannelView);
	if (GuildChannelView) TestEqual(TEXT("Inactive channel increments unread count"),
		GuildChannelView->UnreadCount, 1);
	TestTrue(TEXT("Channel can be marked read"), Community->MarkChatChannelRead(102));
	bool bHistoryApplied = true;
	for (int32 Index = 0; Index < 205; ++Index)
	{
		Message.MessageId = 2000 + Index;
		Message.ServerSequence = 2 + Index;
		Message.Text = FString::Printf(TEXT("history-%d"), Index);
		bHistoryApplied &= Community->ApplyChatMessage(Message, Error);
	}
	TestTrue(TEXT("Ordered history fixture applies"), bHistoryApplied);
	TestEqual(TEXT("Per-channel history is bounded"),
		Community->GetChatMessages(102, 500).Num(), 200);

	FMMOClientGuildState Guild;
	Guild.GuildId = 5001;
	Guild.Name = TEXT("Codex Guild");
	Guild.Tag = TEXT("CG");
	Guild.Level = 3;
	Guild.LeaderCharacterId = 2001;
	Guild.MaximumMembers = 100;
	Guild.CreatedAtMs = 1'000;
	Guild.Revision = 4;
	FMMOClientGuildRank LeaderRank;
	LeaderRank.RankId = 1;
	LeaderRank.DisplayName = TEXT("Guild Master");
	LeaderRank.SortOrder = 0;
	LeaderRank.Permissions = 0xff;
	FMMOClientGuildRank MemberRank;
	MemberRank.RankId = 2;
	MemberRank.DisplayName = TEXT("Member");
	MemberRank.SortOrder = 1;
	MemberRank.Permissions = static_cast<int32>(EMMOClientGuildPermission::GuildChat);
	Guild.Ranks = {LeaderRank, MemberRank};
	FMMOClientGuildMember Leader;
	Leader.CharacterId = 2001;
	Leader.EntityId = 3001;
	Leader.DisplayName = TEXT("Leader");
	Leader.Level = 20;
	Leader.RankId = 1;
	Leader.Presence = EMMOClientSocialPresence::InWorld;
	Leader.JoinedAtMs = 1'000;
	Leader.LastOnlineAtMs = 10'000;
	Leader.Revision = 1;
	FMMOClientGuildMember Member = Leader;
	Member.CharacterId = 2002;
	Member.EntityId = 3002;
	Member.DisplayName = TEXT("Member");
	Member.RankId = 2;
	Guild.Members = {Leader, Member};
	TestTrue(TEXT("Guild snapshot applies"), Community->ApplyGuildSnapshot(Guild, Error));
	TestTrue(TEXT("Leader has invite permission"), Community->HasGuildPermission(
		2001, EMMOClientGuildPermission::Invite));
	TestFalse(TEXT("Member lacks invite permission"), Community->HasGuildPermission(
		2002, EMMOClientGuildPermission::Invite));
	TestTrue(TEXT("Authorized leader can produce guild invite intent"),
		Intents->RequestGuildAction(EMMOClientGuildAction::Invite,
			2003, 0, TEXT(""), Error));
	TestTrue(TEXT("Authorized leader can produce remove-member intent"),
		Intents->RequestGuildAction(EMMOClientGuildAction::RemoveMember,
			2002, 0, TEXT(""), Error));
	TestTrue(TEXT("Authorized leader can update guild MOTD"),
		Intents->RequestGuildAction(EMMOClientGuildAction::SetMotd,
			0, 0, TEXT("New message"), Error));
	TestFalse(TEXT("Guild leader cannot leave while other members remain"),
		Intents->RequestGuildAction(EMMOClientGuildAction::Leave,
			0, 0, TEXT(""), Error));

	FMMOClientGuildInvite GuildInvite;
	GuildInvite.InviteId = 8001;
	GuildInvite.GuildId = 6001;
	GuildInvite.GuildName = TEXT("Other Guild");
	GuildInvite.InviterCharacterId = 2401;
	GuildInvite.InviterName = TEXT("Other Leader");
	GuildInvite.InviteeCharacterId = 2001;
	GuildInvite.CreatedAtMs = 10'000;
	GuildInvite.ExpiresAtMs = 20'000;
	TestTrue(TEXT("Guild invite snapshot applies"),
		Community->ApplyGuildInvites({GuildInvite}, Error));
	TestFalse(TEXT("Existing guild member cannot accept another guild invite"),
		Intents->RequestGuildAction(EMMOClientGuildAction::AcceptInvite,
			0, 8001, TEXT(""), Error));
	TestTrue(TEXT("Existing guild member can decline another guild invite"),
		Intents->RequestGuildAction(EMMOClientGuildAction::DeclineInvite,
			0, 8001, TEXT(""), Error));
	FMMOClientCommunityPanelView CommunityView;
	TestTrue(TEXT("Community panel combines chat and guild state"),
		UMMOClientViewModelLibrary::BuildCommunityPanelView(
			Community, 2001, 20, CommunityView));
	TestTrue(TEXT("Community panel exposes chat"), CommunityView.bHasChat);
	TestTrue(TEXT("Community panel exposes guild"), CommunityView.bInGuild);

	FMMOClientGuildState InvalidGuild = Guild;
	InvalidGuild.Revision = 5;
	InvalidGuild.Members[1].RankId = 99;
	TestFalse(TEXT("Member referencing unknown rank is rejected"),
		Community->ApplyGuildSnapshot(InvalidGuild, Error));
	TestEqual(TEXT("Rejected guild preserves prior revision"),
		Community->GetGuild().Revision, static_cast<int64>(4));

	GameInstance->Shutdown();
	GameInstance->RemoveFromRoot();
	return true;
}

#endif
