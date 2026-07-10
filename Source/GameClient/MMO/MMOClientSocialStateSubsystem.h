#pragma once

#include "CoreMinimal.h"
#include "MMO/Client/MMOSocialTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MMOClientSocialStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOPartyStateChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMMOFriendListChangedSignature);

UCLASS()
class GAMECLIENT_API UMMOClientSocialStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Party")
	FOnMMOPartyStateChangedSignature OnPartyStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "MMO|Social")
	FOnMMOFriendListChangedSignature OnFriendListChanged;

	bool ApplyPartySnapshot(const FMMOClientPartyState& Snapshot, FString& OutError);
	bool ApplyPartyInvites(const TArray<FMMOClientPartyInvite>& Invites, FString& OutError);
	bool ApplyFriendListSnapshot(const FMMOClientFriendListState& Snapshot, FString& OutError);

	void ClearPartyState();
	void ClearAuthoritativeSocialState();

	UFUNCTION(BlueprintPure, Category = "MMO|Party")
	bool HasParty() const { return Party.PartyId > 0 && Party.Revision > 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Party")
	FMMOClientPartyState GetParty() const { return Party; }

	UFUNCTION(BlueprintPure, Category = "MMO|Party")
	TArray<FMMOClientPartyInvite> GetPartyInvites() const { return PartyInvites; }

	UFUNCTION(BlueprintPure, Category = "MMO|Party")
	bool FindPartyMember(int64 CharacterId, FMMOClientPartyMember& OutMember) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Social")
	bool HasFriendList() const { return FriendList.OwnerCharacterId > 0 && FriendList.Revision > 0; }

	UFUNCTION(BlueprintPure, Category = "MMO|Social")
	FMMOClientFriendListState GetFriendList() const { return FriendList; }

	UFUNCTION(BlueprintPure, Category = "MMO|Social")
	bool FindFriend(int64 CharacterId, FMMOClientFriendEntry& OutFriend) const;

	UFUNCTION(BlueprintPure, Category = "MMO|Social")
	bool IsCharacterBlocked(int64 CharacterId) const;

private:
	UPROPERTY(VisibleAnywhere, Category = "MMO|Party")
	FMMOClientPartyState Party;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Party")
	TArray<FMMOClientPartyInvite> PartyInvites;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Social")
	FMMOClientFriendListState FriendList;
};
