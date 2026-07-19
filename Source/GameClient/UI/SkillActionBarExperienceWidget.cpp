#include "UI/SkillActionBarExperienceWidget.h"

#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

void USkillActionBarExperienceWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	ApplyExperiencePercent();
}

void USkillActionBarExperienceWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!IsDesignTime())
	{
		ExperiencePercent = 0.0f;
	}
	ApplyExperiencePercent();
}

void USkillActionBarExperienceWidget::SetExperiencePercent(const float InPercent)
{
	ExperiencePercent = FMath::Clamp(InPercent, 0.0f, 1.0f);
	ApplyExperiencePercent();
}

void USkillActionBarExperienceWidget::ApplyExperiencePercent()
{
	if (ExperienceInkImage)
	{
		if (UMaterialInstanceDynamic* Material = ExperienceInkImage->GetDynamicMaterial())
		{
			Material->SetScalarParameterValue(TEXT("Percent"), ExperiencePercent);
		}
	}
}
