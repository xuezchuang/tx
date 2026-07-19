#include "UI/SkillDetailWidget.h"

#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void USkillDetailWidget::SetEntryData(const FSkillPanelEntryData& InEntry)
{
	if (SkillNameText)
	{
		SkillNameText->SetText(FText::FromString(InEntry.DisplayName));
	}
	if (RankText)
	{
		RankText->SetText(FText::FromString(InEntry.RankText));
	}
	const ESlateVisibility LockVisibility = InEntry.bUnlocked
		? ESlateVisibility::Collapsed
		: ESlateVisibility::HitTestInvisible;
	if (LockedOverlay)
	{
		LockedOverlay->SetVisibility(LockVisibility);
	}
	if (LockImage)
	{
		LockImage->SetVisibility(LockVisibility);
	}
	if (LockedLevelText)
	{
		LockedLevelText->SetText(FText::FromString(InEntry.RequirementText));
		LockedLevelText->SetVisibility(LockVisibility);
	}
}
