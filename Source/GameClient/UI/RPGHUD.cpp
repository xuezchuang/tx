#include "UI/RPGHUD.h"

#include "Attributes/AttributeComponent.h"
#include "Character/PlayerCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Inventory/InventoryComponent.h"
#include "Quest/QuestComponent.h"

void ARPGHUD::DrawHUD()
{
	Super::DrawHUD();

	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(GetOwningPawn());
	if (!PlayerCharacter || !Canvas || !GEngine)
	{
		return;
	}

	const UAttributeComponent* Attributes = PlayerCharacter->GetAttributeComponent();
	const UInventoryComponent* Inventory = PlayerCharacter->GetInventoryComponent();
	const UQuestComponent* Quest = PlayerCharacter->GetQuestComponent();

	float Y = 32.0f;
	const float X = 32.0f;
	const FColor TextColor = FColor::White;

	if (Attributes)
	{
		DrawText(FString::Printf(TEXT("Lv %d  HP %.0f/%.0f  MP %.0f/%.0f  Stamina %.0f/%.0f"),
			Attributes->GetLevel(),
			Attributes->GetCurrentHealth(),
			Attributes->GetMaxHealthValue(),
			Attributes->GetCurrentMana(),
			Attributes->GetMaxManaValue(),
			Attributes->GetCurrentStamina(),
			Attributes->GetMaxStaminaValue()),
			TextColor,
			X,
			Y,
			GEngine->GetSmallFont());
		Y += 20.0f;
	}

	DrawText(TEXT("WASD Move | Mouse Look | Space Jump | Shift Sprint | Q Qinggong | LMB Attack | 1/2/3 Skills | E Interact"),
		TextColor,
		X,
		Y,
		GEngine->GetSmallFont());
	Y += 20.0f;

	if (Inventory)
	{
		DrawText(FString::Printf(TEXT("Inventory stacks: %d"), Inventory->GetItems().Num()), TextColor, X, Y, GEngine->GetSmallFont());
		Y += 20.0f;
	}

	if (Quest)
	{
		const FString QuestText = FString::Printf(TEXT("Quest quest_kill_wolf_001 state: %d"), static_cast<int32>(Quest->GetQuestState(TEXT("quest_kill_wolf_001"))));
		DrawText(QuestText, TextColor, X, Y, GEngine->GetSmallFont());
	}
}
