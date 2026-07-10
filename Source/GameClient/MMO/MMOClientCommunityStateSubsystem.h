#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOCommunityTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOClientCommunityStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOChatStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOGuildStateChangedSignature);

UCLASS()
class GAMECLIENT_API UMMOClientCommunityStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Chat")
	FOnMMOChatStateChangedSignature OnChatStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Guild")
	FOnMMOGuildStateChangedSignature OnGuildStateChanged;

	bool ApplyChatChannelSnapshot(
		const FMMOClientChatChannelListState& Snapshot, FString& OutError);
	bool ApplyChatMessage(const FMMOClientChatMessage& Message, FString& OutError);
	bool ApplyGuildSnapshot(const FMMOClientGuildState& Snapshot, FString& OutError);
	bool ApplyGuildInvites(const TArray<FMMOClientGuildInvite>& Invites, FString& OutError);

	void ClearGuildState();
	void ClearAuthoritativeCommunityState();

	UFUNCTION(BlueprintCallable, Category = "MMO|Chat")
	bool SetActiveChatChannel(int64 ChannelId);

	UFUNCTION(BlueprintCallable, Category = "MMO|Chat")
	bool MarkChatChannelRead(int64 ChannelId);

	UFUNCTION(BlueprintPure, Category = "MMO|Chat")
	FMMOClientChatChannelListState GetChatChannels() const { return ChatChannels; }

	UFUNCTION(BlueprintPure, Category = "MMO|Chat")
	int64 GetActiveChatChannelId() const { return ActiveChatChannelId; }

	UFUNCTION(BlueprintPure, Category = "MMO|Chat")
	TArray<FMMOClientChatMessage> GetChatMessages(int64 ChannelId, int32 MaximumEntries) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Guild")
	bool HasGuild() const { return Guild.GuildId > 0 && Guild.Revision > 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Guild")
	FMMOClientGuildState GetGuild() const { return Guild; }

	UFUNCTION(BlueprintPure, Category = "MMO|Guild")
	TArray<FMMOClientGuildInvite> GetGuildInvites() const { return GuildInvites; }

	UFUNCTION(BlueprintPure, Category = "MMO|Guild")
	bool FindGuildMember(int64 CharacterId, FMMOClientGuildMember& OutMember) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Guild")
	bool FindGuildRank(int32 RankId, FMMOClientGuildRank& OutRank) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Guild")
	bool HasGuildPermission(int64 CharacterId, EMMOClientGuildPermission Permission) const;

private:
	void TrimChatHistory(int64 ChannelId);

	UPROPERTY(VisibleAnywhere, Category = "MMO|Chat")
	FMMOClientChatChannelListState ChatChannels;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Chat")
	TArray<FMMOClientChatMessage> ChatMessages;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Chat")
	int64 ActiveChatChannelId = 0;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Guild")
	FMMOClientGuildState Guild;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Guild")
	TArray<FMMOClientGuildInvite> GuildInvites;

	TSet<int64> ChatMessageIds;
	int32 MaximumMessagesPerChannel = 200;
	int32 MaximumTotalMessages = 1000;
};
