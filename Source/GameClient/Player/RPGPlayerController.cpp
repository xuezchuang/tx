#include "Player/RPGPlayerController.h"

#include "InputCoreTypes.h"
#include "UI/SkillPanelWidget.h"

ARPGPlayerController::ARPGPlayerController()
{
}

void ARPGPlayerController::BeginPlay()
{
	Super::BeginPlay();

	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
}

void ARPGPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (WasInputKeyJustPressed(EKeys::P))
	{
		ToggleSkillPanel();
	}
}

void ARPGPlayerController::ToggleSkillPanel()
{
	if (SkillPanelWidget && SkillPanelWidget->GetVisibility() == ESlateVisibility::Visible)
	{
		HideSkillPanel();
		return;
	}

	ShowSkillPanel();
}

void ARPGPlayerController::ShowSkillPanel()
{
	if (!SkillPanelWidget)
	{
		TSubclassOf<USkillPanelWidget> WidgetClass = SkillPanelWidgetClass;
		if (!WidgetClass)
		{
			static const FSoftClassPath ComposedSkillPanelPath(
				TEXT("/Game/GameClient/UI/Skills/Widgets/"
					"WBP_SkillPanel_Composed.WBP_SkillPanel_Composed_C"));
			WidgetClass = Cast<UClass>(ComposedSkillPanelPath.TryLoad());
		}
		if (!WidgetClass)
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT("[RPG] Missing composed skill panel Widget Blueprint: "
					"/Game/GameClient/UI/Skills/Widgets/WBP_SkillPanel_Composed"));
			return;
		}
		SkillPanelWidget = CreateWidget<USkillPanelWidget>(this, WidgetClass);
		if (SkillPanelWidget)
		{
			SkillPanelWidget->AddToViewport(80);
		}
	}

	if (!SkillPanelWidget)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Failed to create skill panel widget"));
		return;
	}

	SkillPanelWidget->SetVisibility(ESlateVisibility::Visible);
	SkillPanelWidget->OpenCategory(0);

	bShowMouseCursor = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetWidgetToFocus(SkillPanelWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
	UE_LOG(LogTemp, Log, TEXT("[RPG] Skill panel opened"));
}

void ARPGPlayerController::HideSkillPanel()
{
	if (SkillPanelWidget)
	{
		SkillPanelWidget->SetVisibility(ESlateVisibility::Collapsed);
	}

	bShowMouseCursor = false;
	SetInputMode(FInputModeGameOnly());
	UE_LOG(LogTemp, Log, TEXT("[RPG] Skill panel closed"));
}
