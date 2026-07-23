#include "UI/SkillActionBarCenterControlWidget.h"
#include "UI/SkillActionBarSlotWidget.h"
#include "UI/SkillActionBarWidget.h"

#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSkillActionBarAssetContractTest,
	"GameClient.UI.ActionBar.AssetContract",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSkillActionBarAssetContractTest::RunTest(const FString& Parameters)
{
	(void)Parameters;
	UClass* MainClass = LoadClass<USkillActionBarWidget>(nullptr,
		TEXT("/Game/GameClient/UI/HUD/ActionBar/WBP_SkillActionBar.WBP_SkillActionBar_C"));
	TestNotNull(TEXT("The main action-bar generated class loads"), MainClass);
	if (!MainClass)
	{
		return false;
	}
	TestTrue(TEXT("The main asset keeps the native action-bar parent"),
		MainClass->IsChildOf(USkillActionBarWidget::StaticClass()));
	UWidgetBlueprintGeneratedClass* MainGeneratedClass =
		Cast<UWidgetBlueprintGeneratedClass>(MainClass);
	UWidgetTree* MainTree = MainGeneratedClass
		? MainGeneratedClass->GetWidgetTreeArchetype() : nullptr;
	TestNotNull(TEXT("The main action-bar has a compiled widget tree"), MainTree);
	if (!MainTree)
	{
		return false;
	}

	for (int32 SlotIndex = 1; SlotIndex <= 10; ++SlotIndex)
	{
		const FName SlotName(*FString::Printf(TEXT("RuntimeSlot%02d"), SlotIndex));
		UWidget* Slot = MainTree->FindWidget(SlotName);
		TestNotNull(*FString::Printf(TEXT("Main slot %s exists"),
			*SlotName.ToString()), Slot);
		TestTrue(*FString::Printf(TEXT("Main slot %s keeps its native class"),
			*SlotName.ToString()), Slot && Slot->IsA<USkillActionBarSlotWidget>());
	}
	UWidget* CenterControl = MainTree->FindWidget(TEXT("CenterControl"));
	TestTrue(TEXT("The center control keeps its native class"),
		CenterControl
		&& CenterControl->IsA<USkillActionBarCenterControlWidget>());

	for (int32 BarIndex = 1; BarIndex <= 3; ++BarIndex)
	{
		const FName BarName(*FString::Printf(
			TEXT("FloatingSkillBar%02d"), BarIndex));
		UWidget* FloatingBar = MainTree->FindWidget(BarName);
		TestNotNull(*FString::Printf(TEXT("Floating bar %s exists"),
			*BarName.ToString()), FloatingBar);
		TestTrue(*FString::Printf(TEXT("Floating bar %s keeps the action-bar parent"),
			*BarName.ToString()), FloatingBar
			&& FloatingBar->IsA<USkillActionBarWidget>());
		UWidgetBlueprintGeneratedClass* FloatingGeneratedClass = FloatingBar
			? Cast<UWidgetBlueprintGeneratedClass>(FloatingBar->GetClass()) : nullptr;
		UWidgetTree* FloatingTree = FloatingGeneratedClass
			? FloatingGeneratedClass->GetWidgetTreeArchetype() : nullptr;
		TestNotNull(*FString::Printf(
			TEXT("Floating bar %s has a compiled widget tree"),
			*BarName.ToString()), FloatingTree);
		if (!FloatingTree)
		{
			continue;
		}
		TestNotNull(*FString::Printf(
			TEXT("Floating bar %s exposes its drag handle"),
			*BarName.ToString()), FloatingTree->FindWidget(TEXT("DragHandle")));
		for (int32 SlotIndex = 1; SlotIndex <= 10; ++SlotIndex)
		{
			const FName SlotName(*FString::Printf(
				TEXT("RuntimeSlot%02d"), SlotIndex));
			UWidget* Slot = FloatingTree->FindWidget(SlotName);
			TestTrue(*FString::Printf(
				TEXT("Floating bar %s slot %s keeps its native class"),
				*BarName.ToString(), *SlotName.ToString()),
				Slot && Slot->IsA<USkillActionBarSlotWidget>());
		}
	}
	return true;
}

#endif
