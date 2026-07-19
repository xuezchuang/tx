#include "UI/RPGHUD.h"

#include "Character/PlayerCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Inventory/InventoryComponent.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientSocialStateSubsystem.h"
#include "MMO/MMOClientViewModelLibrary.h"
#include "Quest/QuestComponent.h"
#include "UI/SkillActionBarWidget.h"
#include "UI/UnitStatusWidget.h"

namespace
{
	TAutoConsoleVariable<int32> CVarShowRPGDebugHud(
		TEXT("rpg.ShowDebugHud"),
		0,
		TEXT("Shows the legacy RPG HUD diagnostic text when set to 1."),
		ECVF_Default);
}

ARPGHUD::ARPGHUD()
{
}

void ARPGHUD::BeginPlay()
{
	Super::BeginPlay();
	if (!SkillActionBarWidgetClass)
	{
		SkillActionBarWidgetClass = LoadClass<USkillActionBarWidget>(nullptr,
			TEXT("/Game/GameClient/UI/HUD/ActionBar/WBP_SkillActionBar.WBP_SkillActionBar_C"));
	}
	if (!PlayerStatusWidgetClass)
	{
		PlayerStatusWidgetClass = LoadClass<UUnitStatusWidget>(nullptr,
			TEXT("/Game/GameClient/UI/HUD/UnitStatus/WBP_PlayerStatusFrame.WBP_PlayerStatusFrame_C"));
	}
	if (!TargetStatusWidgetClass)
	{
		TargetStatusWidgetClass = LoadClass<UUnitStatusWidget>(nullptr,
			TEXT("/Game/GameClient/UI/HUD/UnitStatus/WBP_TargetStatusFrame.WBP_TargetStatusFrame_C"));
	}
	EnsureSkillActionBar();
	EnsureUnitStatusWidgets();
}

void ARPGHUD::EnsureUnitStatusWidgets()
{
	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController) return;
	if (!PlayerStatusWidget && PlayerStatusWidgetClass)
	{
		PlayerStatusWidget = CreateWidget<UUnitStatusWidget>(
			PlayerController, PlayerStatusWidgetClass);
		if (PlayerStatusWidget)
		{
			PlayerStatusWidget->InitializeForMode(EUnitStatusWidgetMode::Player);
			PlayerStatusWidget->AddToViewport(30);
		}
	}
	if (!TargetStatusWidget && TargetStatusWidgetClass)
	{
		TargetStatusWidget = CreateWidget<UUnitStatusWidget>(
			PlayerController, TargetStatusWidgetClass);
		if (TargetStatusWidget)
		{
			TargetStatusWidget->InitializeForMode(EUnitStatusWidgetMode::Target);
			TargetStatusWidget->AddToViewport(30);
		}
	}
}

void ARPGHUD::EnsureSkillActionBar()
{
	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || SkillActionBarWidget) return;
	TSubclassOf<USkillActionBarWidget> WidgetClass = SkillActionBarWidgetClass;
	if (!WidgetClass)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Skill action bar Blueprint class is unavailable; no fallback layout will be created"));
		return;
	}
	SkillActionBarWidget = CreateWidget<USkillActionBarWidget>(
		PlayerController, WidgetClass);
	if (SkillActionBarWidget)
	{
		SkillActionBarWidget->AddToViewport(20);
		UE_LOG(LogTemp, Log, TEXT("[RPG] Skill action bar added to viewport"));
	}
}

void ARPGHUD::DrawHUD()
{
	Super::DrawHUD();
	EnsureSkillActionBar();
	EnsureUnitStatusWidgets();

	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(GetOwningPawn());
	if (!PlayerCharacter || !Canvas || !GEngine)
	{
		return;
	}

	float Y = 190.0f;
	const float X = 32.0f;
	const FColor TextColor = FColor::White;

	FMMOClientCharacterHudView HudView;
	const bool bHasHudView = UMMOClientViewModelLibrary::BuildCharacterHudView(PlayerCharacter, 0, HudView);

	if (CVarShowRPGDebugHud.GetValueOnGameThread() == 0)
	{
		return;
	}

	if (bHasHudView)
	{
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

	const UInventoryComponent* Inventory = PlayerCharacter->GetInventoryComponent();
	const UQuestComponent* Quest = PlayerCharacter->GetQuestComponent();
	DrawText(TEXT("WASD Move | Mouse Look | Space Jump | Shift Sprint | Q Qinggong | Tab Target | LMB Attack | 1/2/3 Skills | E Interact | P Skill Panel"),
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
