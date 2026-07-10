#include "UI/RPGHUD.h"

#include "Character/PlayerCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Inventory/InventoryComponent.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientSocialStateSubsystem.h"
#include "MMO/MMOClientViewModelLibrary.h"
#include "Quest/QuestComponent.h"

void ARPGHUD::DrawHUD()
{
	Super::DrawHUD();

	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(GetOwningPawn());
	if (!PlayerCharacter || !Canvas || !GEngine)
	{
		return;
	}

	const UInventoryComponent* Inventory = PlayerCharacter->GetInventoryComponent();
	const UQuestComponent* Quest = PlayerCharacter->GetQuestComponent();

	float Y = 32.0f;
	const float X = 32.0f;
	const FColor TextColor = FColor::White;

	FMMOClientCharacterHudView HudView;
	if (UMMOClientViewModelLibrary::BuildCharacterHudView(PlayerCharacter, 0, HudView))
	{
		DrawText(FString::Printf(TEXT("%sLv %d  HP %.0f/%.0f  MP %.0f/%.0f  Stamina %.0f/%.0f"),
			HudView.bAuthoritativeOnline ? TEXT("[MMO] ") : TEXT("[Local] "),
			HudView.Character.Level,
			HudView.Health.Current, HudView.Health.Maximum,
			HudView.Mana.Current, HudView.Mana.Maximum,
			HudView.Stamina.Current, HudView.Stamina.Maximum),
			TextColor,
			X,
			Y,
			GEngine->GetSmallFont());
		Y += 20.0f;
		if (HudView.CastBar.bActive)
		{
			DrawText(FString::Printf(TEXT("Casting skill %lld  %.0f%%"),
				HudView.CastBar.State.SkillId, HudView.CastBar.Progress * 100.0f),
				FColor::Cyan, X, Y, GEngine->GetSmallFont());
			Y += 20.0f;
		}
		if (HudView.CurrentTarget.bValid)
		{
			DrawText(FString::Printf(TEXT("Target %lld  kind=%d  distance=%.0f"),
				HudView.CurrentTarget.Entity.EntityId,
				static_cast<int32>(HudView.CurrentTarget.Entity.Kind),
				HudView.CurrentTarget.Distance),
				HudView.CurrentTarget.Disposition == EMMOClientTargetDisposition::Hostile
					? FColor::Red : FColor::Yellow,
				X, Y, GEngine->GetSmallFont());
			Y += 20.0f;
		}
	}

	DrawText(TEXT("WASD Move | Mouse Look | Space Jump | Shift Sprint | Q Qinggong | Tab Target | LMB Attack | 1/2/3 Skills | E Interact"),
		TextColor,
		X,
		Y,
		GEngine->GetSmallFont());
	Y += 20.0f;

	const UGameInstance* GameInstance = PlayerCharacter->GetGameInstance();
	const UMMOClientStateSubsystem* ClientState = GameInstance
		? GameInstance->GetSubsystem<UMMOClientStateSubsystem>() : nullptr;
	FMMOClientInventoryPanelView InventoryView;
	if (UMMOClientViewModelLibrary::BuildInventoryPanelView(ClientState, InventoryView))
	{
		DrawText(FString::Printf(TEXT("Items: %d  Containers: %d  Equipped: %d"),
			InventoryView.Items.Num(), InventoryView.Containers.Num(), InventoryView.EquippedItems.Num()),
			TextColor, X, Y, GEngine->GetSmallFont());
		Y += 20.0f;
	}
	else if (Inventory)
	{
		DrawText(FString::Printf(TEXT("Inventory stacks: %d"), Inventory->GetItems().Num()), TextColor, X, Y, GEngine->GetSmallFont());
		Y += 20.0f;
	}

	FMMOClientQuestTrackerView QuestView;
	if (UMMOClientViewModelLibrary::BuildQuestTrackerView(Quest, QuestView))
	{
		DrawText(FString::Printf(TEXT("Active quests: %d  Journal rev: %lld"),
			QuestView.ActiveQuests.Num(), QuestView.Revision), TextColor, X, Y, GEngine->GetSmallFont());
	}
	else if (Quest)
	{
		DrawText(FString::Printf(TEXT("Local active quests: %d"),
			Quest->GetQuestProgressArray().Num()), TextColor, X, Y, GEngine->GetSmallFont());
		Y += 20.0f;
	}

	const UMMOClientSocialStateSubsystem* SocialState = GameInstance
		? GameInstance->GetSubsystem<UMMOClientSocialStateSubsystem>() : nullptr;
	FMMOClientSocialPanelView SocialView;
	if (ClientState && ClientState->HasAuthoritativeState()
		&& UMMOClientViewModelLibrary::BuildSocialPanelView(SocialState,
			ClientState->GetStateViewRef().Character.CharacterId, SocialView))
	{
		DrawText(FString::Printf(TEXT("Party: %d  Friends: %d  Invites: %d"),
			SocialView.bInParty ? SocialView.Party.Members.Num() : 0,
			SocialView.bHasFriendList ? SocialView.FriendList.Friends.Num() : 0,
			SocialView.PartyInvites.Num()), TextColor, X, Y, GEngine->GetSmallFont());
	}
}
