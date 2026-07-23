#include "UI/SkillActionBarCenterControlWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"

void USkillActionBarCenterControlWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	RefreshExpandToggleVisual();
}

void USkillActionBarCenterControlWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (CenterExpandToggleButton)
	{
		CenterExpandToggleButton->OnClicked.RemoveDynamic(
			this, &USkillActionBarCenterControlWidget::HandleExpandToggleClicked);
		CenterExpandToggleButton->OnClicked.AddDynamic(
			this, &USkillActionBarCenterControlWidget::HandleExpandToggleClicked);
	}
	RefreshExpandToggleVisual();
}

void USkillActionBarCenterControlWidget::NativeDestruct()
{
	if (CenterExpandToggleButton)
	{
		CenterExpandToggleButton->OnClicked.RemoveDynamic(
			this, &USkillActionBarCenterControlWidget::HandleExpandToggleClicked);
	}
	Super::NativeDestruct();
}

void USkillActionBarCenterControlWidget::HandleExpandToggleClicked()
{
	bExpanded = !bExpanded;
	RefreshExpandToggleVisual();
	OnExpandedChanged.Broadcast(bExpanded);
}

void USkillActionBarCenterControlWidget::RefreshExpandToggleVisual()
{
	if (CenterExpandArrowImage)
	{
		CenterExpandArrowImage->SetRenderTransformAngle(bExpanded ? 180.0f : 0.0f);
	}
	if (CenterExpandToggleButton)
	{
		CenterExpandToggleButton->SetToolTipText(FText::FromString(
			bExpanded
				? TEXT("收起浮动快捷栏")
				: TEXT("展开浮动快捷栏")));
	}
}
