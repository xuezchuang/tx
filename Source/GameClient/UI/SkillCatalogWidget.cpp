#include "UI/SkillCatalogWidget.h"

#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "UI/SkillListEntryWidget.h"
#include "UI/SkillPanelTypes.h"
#include "UI/SkillSchoolTabWidget.h"
#include "UObject/SoftObjectPath.h"

void USkillCatalogWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (IsDesignTime())
	{
		BuildDesignTimePreview();
	}
}

void USkillCatalogWidget::BuildDesignTimePreview()
{
	if (SchoolTabListBox)
	{
		SchoolTabListBox->ClearChildren();
		const TSubclassOf<USkillSchoolTabWidget> SchoolTabClass = ResolveSchoolTabClass();
		if (SchoolTabClass)
		{
			struct FPreviewSchool
			{
				const TCHAR* Label;
				const TCHAR* IconPath;
				bool bSelected;
			};

			const FPreviewSchool PreviewSchools[] = {
				{TEXT("天回云舞剑"), TEXT("/Game/Placeholder/SkillIcons/T_Skill_Tianhui_Passive.T_Skill_Tianhui_Passive"), false},
				{TEXT("御剑术"), TEXT("/Game/Placeholder/SkillIcons/T_Skill_YujianArt.T_Skill_YujianArt"), false},
				{TEXT("仙心弈剑诀"), TEXT("/Game/Placeholder/SkillIcons/T_Skill_XianxinSwordArt.T_Skill_XianxinSwordArt"), true},
			};

			for (int32 Index = 0; Index < UE_ARRAY_COUNT(PreviewSchools); ++Index)
			{
				const FPreviewSchool& Preview = PreviewSchools[Index];
				USkillSchoolTabWidget* Tab = CreateWidget<USkillSchoolTabWidget>(this, SchoolTabClass);
				if (!Tab)
				{
					continue;
				}
				Tab->SetCategoryData(
					Index,
					FText::FromString(Preview.Label),
					LoadPreviewIcon(Preview.IconPath),
					Preview.bSelected);
				if (UVerticalBoxSlot* TabSlot = SchoolTabListBox->AddChildToVerticalBox(Tab))
				{
					TabSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
					TabSlot->SetHorizontalAlignment(HAlign_Fill);
				}
			}
		}
	}

	if (SpecialSkillEntry)
	{
		FSkillPanelEntryData PassiveEntry;
		PassiveEntry.NumericSkillId = 11107;
		PassiveEntry.SkillId = TEXT("skill_xianxin_yijianjue");
		PassiveEntry.DisplayName = TEXT("仙心弈剑诀");
		PassiveEntry.SummaryText = TEXT("");
		PassiveEntry.Level = 14;
		PassiveEntry.bUnlocked = true;
		PassiveEntry.bPassive = true;
		PassiveEntry.bCanBind = false;
		SpecialSkillEntry->SetEntryData(
			PassiveEntry,
			LoadPreviewIcon(TEXT("/Game/Placeholder/SkillIcons/T_Skill_XianxinSwordArt.T_Skill_XianxinSwordArt")),
			false);
	}
}

TSubclassOf<USkillSchoolTabWidget> USkillCatalogWidget::ResolveSchoolTabClass() const
{
	static const FSoftClassPath ClassPath(
		TEXT("/Game/GameClient/UI/Skills/Widgets/"
			"WBP_SkillSchoolTab.WBP_SkillSchoolTab_C"));
	return Cast<UClass>(ClassPath.TryLoad());
}

UTexture2D* USkillCatalogWidget::LoadPreviewIcon(const TCHAR* AssetPath) const
{
	return Cast<UTexture2D>(StaticLoadObject(UTexture2D::StaticClass(), nullptr, AssetPath));
}
