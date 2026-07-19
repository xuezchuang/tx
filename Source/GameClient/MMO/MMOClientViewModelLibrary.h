#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MMO/MMOClientViewModels.h"
#include "MMOClientViewModelLibrary.generated.h"

class APlayerCharacter;
class UMMOClientStateSubsystem;
class UMMOCombatStateSubsystem;
class UMMOClientSocialStateSubsystem;
class UMMOClientCommunityStateSubsystem;
class UMMOClientEconomyStateSubsystem;
class UMMOWorldInteractionStateSubsystem;
class UQuestComponent;

UCLASS()
class GAMECLIENT_API UMMOClientViewModelLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildCharacterHudView(
		const APlayerCharacter* Player, int64 ServerNowMs, FMMOClientCharacterHudView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildPlayerUnitStatusView(
		const APlayerCharacter* Player, FMMOClientUnitStatusView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildTargetUnitStatusView(
		const APlayerCharacter* Player, FMMOClientUnitStatusView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildInventoryPanelView(
		const UMMOClientStateSubsystem* ClientState, FMMOClientInventoryPanelView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildQuestTrackerView(
		const UQuestComponent* QuestComponent, FMMOClientQuestTrackerView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildLootPanelView(const UMMOWorldInteractionStateSubsystem* WorldState,
		int64 LootInstanceId, int64 CharacterId, int64 ServerNowMs,
		FMMOClientLootPanelView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildShopPanelView(const UMMOWorldInteractionStateSubsystem* WorldState,
		int64 ShopId, int64 CharacterId, FMMOClientShopPanelView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static void BuildCombatLogView(const UMMOCombatStateSubsystem* CombatState,
		int32 MaximumEntries, FMMOClientCombatLogView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildSocialPanelView(const UMMOClientSocialStateSubsystem* SocialState,
		int64 LocalCharacterId, FMMOClientSocialPanelView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildCommunityPanelView(
		const UMMOClientCommunityStateSubsystem* CommunityState,
		int64 LocalCharacterId, int32 MaximumChatEntries,
		FMMOClientCommunityPanelView& OutView);

	UFUNCTION(BlueprintPure, Category = "MMO|UI")
	static bool BuildEconomyPanelView(
		const UMMOClientEconomyStateSubsystem* EconomyState,
		int64 LocalCharacterId, FMMOClientEconomyPanelView& OutView);
};
