#include "UI/SkillPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/PlayerCharacter.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "Skill/SkillComponent.h"
#include "UI/DialogSideNavWidget.h"
#include "UI/SkillCatalogWidget.h"
#include "UI/SkillDetailWidget.h"
#include "UI/SkillListEntryWidget.h"
#include "UI/SkillListWidget.h"
#include "UI/SkillSchoolTabWidget.h"
#include "UI/WindowChromeWidget.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/SoftObjectPath.h"

namespace
{
const FLinearColor TooltipTitleColor(0.92f, 0.34f, 1.0f, 1.0f);
const FLinearColor TooltipAlertColor(1.0f, 0.08f, 0.06f, 1.0f);
const FLinearColor TooltipBodyColor(0.96f, 0.96f, 0.94f, 1.0f);

FText SkillText(const FString& Text)
{
	return FText::FromString(Text);
}

void SetTextStyle(UTextBlock* TextBlock, int32 Size, const FLinearColor& Color)
{
	if (!TextBlock)
	{
		return;
	}

	FSlateFontInfo Font = TextBlock->GetFont();
	Font.Size = Size;
	TextBlock->SetFont(Font);
	TextBlock->SetColorAndOpacity(FSlateColor(Color));
	TextBlock->SetJustification(ETextJustify::Left);
}

FSkillPanelEntryData MakeSkillEntry(
	const FString& SkillId,
	const FString& DisplayName,
	const FString& RankText,
	const FString& SummaryText,
	const FString& StatsText,
	const FString& MainDescription,
	const FString& DetailDescription,
	const FString& RequirementText,
	int32 Level,
	bool bUnlocked,
	bool bPassive = false,
	int64 NumericSkillId = 0)
{
	FSkillPanelEntryData Entry;
	Entry.NumericSkillId = NumericSkillId;
	Entry.SkillId = SkillId;
	Entry.DisplayName = DisplayName;
	Entry.RankText = RankText;
	Entry.SummaryText = SummaryText;
	Entry.StatsText = StatsText;
	Entry.MainDescription = MainDescription;
	Entry.DetailDescription = DetailDescription;
	Entry.RequirementText = RequirementText;
	Entry.HintText = TEXT("按【ALT】切换简要信息");
	Entry.Level = Level;
	Entry.bUnlocked = bUnlocked;
	Entry.bPassive = bPassive;
	return Entry;
}

void AddTooltipLine(
	UWidgetTree* Tree,
	UVerticalBox* Box,
	const FString& Text,
	const int32 Size,
	const FLinearColor& Color,
	const float WrapTextAt,
	const float BottomPadding = 0.0f)
{
	if (!Tree || !Box || Text.IsEmpty())
	{
		return;
	}

	UTextBlock* Line = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Line->SetText(SkillText(Text));
	Line->SetAutoWrapText(true);
	Line->SetWrapTextAt(WrapTextAt);
	Line->SetShadowOffset(FVector2D(1.0f, 1.0f));
	Line->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
	SetTextStyle(Line, Size, Color);
	FSlateFontInfo Font = Line->GetFont();
	Font.TypefaceFontName = Size >= 15 ? TEXT("Bold") : TEXT("Regular");
	Line->SetFont(Font);
	Box->AddChildToVerticalBox(Line);
	if (UVerticalBoxSlot* LineSlot = Cast<UVerticalBoxSlot>(Line->Slot))
	{
		LineSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, BottomPadding));
		LineSlot->SetHorizontalAlignment(HAlign_Fill);
		LineSlot->SetVerticalAlignment(VAlign_Top);
	}
}
}

USkillPanelWidget::USkillPanelWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FClassFinder<UUserWidget> TooltipClassFinder(
		TEXT("/Game/GameClient/UI/Common/Tooltips/WBP_RPGTooltip"));
	TooltipWidgetClass = TooltipClassFinder.Class;
}

void USkillPanelWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	const bool bUseReferencePreview = IsDesignTime();
	const auto SetFooterValue = [this, bUseReferencePreview](
		const FName WidgetName,
		const TCHAR* PreviewValue)
	{
		if (UTextBlock* ValueText = Cast<UTextBlock>(GetWidgetFromName(WidgetName)))
		{
			ValueText->SetText(FText::FromString(
				bUseReferencePreview ? PreviewValue : TEXT("--")));
		}
	};

	SetFooterValue(TEXT("SkillPointText"), TEXT("181626"));
	SetFooterValue(TEXT("GoldAmountText"), TEXT("0"));
	SetFooterValue(TEXT("SilverAmountText"), TEXT("0"));
	SetFooterValue(TEXT("RoseAmountText"), TEXT("1"));
	SetFooterValue(TEXT("BoundGoldAmountText"), TEXT("10"));
	SetFooterValue(TEXT("BoundSilverAmountText"), TEXT("65"));
	SetFooterValue(TEXT("BoundRoseAmountText"), TEXT("3"));
}

void USkillPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetIsFocusable(true);
	InitializeChildWidgets();
	if (USkillComponent* Skills = GetOwningSkillComponent())
	{
		Skills->OnAuthoritativeSkillStateChanged.RemoveDynamic(
			this, &USkillPanelWidget::OnAuthoritativeSkillStateChanged);
		Skills->OnAuthoritativeSkillStateChanged.AddDynamic(
			this, &USkillPanelWidget::OnAuthoritativeSkillStateChanged);
	}
	BuildCategoryData();
	if (Categories.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("Skill panel has no category data to display"));
		return;
	}
	OpenCategory(FMath::Clamp(ActiveCategoryIndex, 0, Categories.Num() - 1));
}

void USkillPanelWidget::NativeDestruct()
{
	if (WindowChrome)
	{
		WindowChrome->OnCloseRequested.RemoveDynamic(
			this, &USkillPanelWidget::OnCloseClicked);
	}

	if (USkillComponent* Skills = GetOwningSkillComponent())
	{
		Skills->OnAuthoritativeSkillStateChanged.RemoveDynamic(
			this, &USkillPanelWidget::OnAuthoritativeSkillStateChanged);
	}
	Super::NativeDestruct();
}

FReply USkillPanelWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape)
	{
		OnCloseClicked();
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void USkillPanelWidget::OpenCategory(int32 CategoryIndex)
{
	if (!Categories.IsValidIndex(CategoryIndex))
	{
		return;
	}

	ActiveCategoryIndex = CategoryIndex;
	SelectedSkillIndex = 0;
	RefreshCategoryButtons();
	RefreshSkillList();
}

void USkillPanelWidget::BuildCategoryData()
{
	Categories.Reset();
	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const UConfigManager* ConfigManager = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const USkillComponent* SkillComponent = GetOwningSkillComponent();
	const bool bHasAuthoritativeSkillBook = SkillComponent
		&& SkillComponent->IsAuthoritativeSkillBookActive();
	if (ConfigManager && !ConfigManager->GetYijianSkillCatalog().IsEmpty())
	{
		const TArray<FString> SchoolIds = {
			TEXT("TianhuiYunwujian"), TEXT("Yujianshu"), TEXT("XianxinYijianjue")};
		for (const FString& SchoolId : SchoolIds)
		{
			const TArray<FYijianSkillDefinition> Skills =
				ConfigManager->GetYijianSkillsBySchool(SchoolId);
			if (Skills.IsEmpty()) continue;
			FSkillPanelCategoryData Category;
			Category.CategoryName = Skills[0].SchoolName;
			Category.IconSkillId = Skills.Last().SkillId;
			for (const FYijianSkillDefinition& Skill : Skills)
			{
				FMMOClientLearnedSkill LearnedSkill;
				const bool bLearned = !bHasAuthoritativeSkillBook
					|| SkillComponent->FindLearnedSkill(Skill.NumericSkillId, LearnedSkill);
				const FYijianSkillLevelConfig* ReferenceLevel =
					Skill.GetReferenceLevelDefinition();
				const int32 DisplayLevel = bHasAuthoritativeSkillBook
					? (bLearned ? LearnedSkill.Level : 0)
					: (ReferenceLevel ? ReferenceLevel->Level : 0);
				const FYijianSkillLevelConfig* Level = bHasAuthoritativeSkillBook && bLearned
					? Skill.FindLevel(LearnedSkill.Level) : ReferenceLevel;
				if (!Level && bLearned)
				{
					// A newly learned level may arrive before its data row. Keep the
					// reference snapshot visible while retaining the authoritative level.
					Level = ReferenceLevel;
				}
				FString Stats;
				FString Details;
				if (Level)
				{
					const FString CastText = Level->CastTimeMs == 0
						? TEXT("瞬间施放")
						: FString::Printf(TEXT("%.1f 秒"), Level->CastTimeMs / 1000.0f);
					Stats = FString::Printf(
						TEXT("技力：%d        射程：%.0f\n聚气：%s    回气：%.2f 秒\n调息：%.2f 秒    威力：%.0f%%"),
						Level->SkillEnergyCost, Level->RangeUnits, *CastText,
						Level->CooldownMs / 1000.0f, Level->GlobalCooldownMs / 1000.0f,
						Level->PowerPercent);
					for (const FYijianSkillEffectConfig& Effect : Level->Effects)
					{
						if (!Effect.Notes.IsEmpty())
						{
							if (!Details.IsEmpty()) Details += TEXT("\n");
							Details += Effect.Notes;
						}
					}
				}
				const FString Requirement = Skill.RequiredWeaponTag.IsEmpty()
					? FString()
					: FString::Printf(TEXT("需要装备[%s]才能施展。"),
						Skill.RequiredWeaponTag == TEXT("weapon.sword_box") ? TEXT("剑匣") : TEXT("剑"));
				FString RankText = bHasAuthoritativeSkillBook
					? (bLearned
						? FString::Printf(TEXT("已领悟 · 等级 %d"), LearnedSkill.Level)
						: TEXT("尚未领悟"))
					: FString::Printf(TEXT("开发预览 · 等级 %d"), DisplayLevel);
				if (!Skill.ReferenceLevelConfirmed)
				{
					RankText += TEXT("（截图资料等级待确认）");
				}
				Category.Skills.Add(MakeSkillEntry(
					Skill.SkillId,
					Skill.DisplayName,
					RankText,
					Skill.ImplementationState,
					Stats,
					Skill.Description,
					Details,
					Requirement,
					DisplayLevel,
					bLearned,
					Skill.IsPassive(),
					Skill.NumericSkillId));
			}
			Categories.Add(MoveTemp(Category));
		}
		if (!Categories.IsEmpty())
		{
			return;
		}
		Categories.Reset();
	}

	FSkillPanelCategoryData SwordDance;
	SwordDance.CategoryName = TEXT("天回云舞剑");
	SwordDance.IconSkillId = TEXT("skill_tianhui_passive");
	SwordDance.Skills = {
		MakeSkillEntry(
			TEXT("skill_tianhui_xuanyan"),
			TEXT("炫炎"),
			TEXT("初窥门径"),
			TEXT("初窥门径"),
			TEXT("技力：4        射程：4\n聚气：瞬间施放    回气：2.00\n伤害类型：挥砍    威力：65%"),
			TEXT("武功。攻击增加11~18，并附加4点火系伤害；同时有一定的几率（状态命中力45）让目标进入3秒的1级盲目状态。需要调息1秒才能施展其他技能。"),
			TEXT("盲目：命中力下降27"),
			TEXT("需要装备[剑]才能施展。"),
			1,
			true),
		MakeSkillEntry(
			TEXT("skill_tianhui_tingyu"),
			TEXT("听雨"),
			TEXT("真诀"),
			TEXT("尚未领悟"),
			TEXT("技力：16\n聚气：1        回气：30.00"),
			TEXT("真诀。附加水系伤害20点，每次普通攻击有20%的几率发动缚体效果。需要调息1.5秒才能施展其他技能。"),
			TEXT("缚体：绝对回避率下降40%"),
			TEXT("需要装备[剑]才能施展。"),
			0,
			false),
		MakeSkillEntry(
			TEXT("skill_tianhui_liufeng"),
			TEXT("流风"),
			TEXT("初窥门径"),
			TEXT("尚未领悟"),
			TEXT("技力：16\n聚气：瞬间施放    回气：9.00\n伤害类型：挥砍    威力：100%"),
			TEXT("武功。攻击增加33~55，并附加44点风系伤害；有一定几率（状态命中力115）使目标在6秒内施法保护力下降31。需要调息1.5秒才能施展其他技能。"),
			TEXT("郁气：疾语降低52%，施法保护力下降31。"),
			TEXT("需要装备[剑]才能施展。"),
			0,
			false),
		MakeSkillEntry(
			TEXT("skill_tianhui_guiyuan"),
			TEXT("归元"),
			TEXT("兵解"),
			TEXT("尚未领悟"),
			TEXT("技力：28\n聚气：瞬间施放    回气：12.00\n伤害类型：挥砍    威力：130%"),
			TEXT("武功。攻击增加108~180，并附加144点元系伤害。需要调息1.5秒才能施展其他技能。"),
			TEXT(""),
			TEXT("需要装备[剑]才能施展。"),
			0,
			false),
		MakeSkillEntry(
			TEXT("skill_tianhui_huanxin"),
			TEXT("幻心"),
			TEXT("兵解"),
			TEXT("尚未领悟"),
			TEXT("技力：61\n聚气：瞬间施放    回气：60.00"),
			TEXT("奇策。以心为剑，并且自身挥砍加成力提升294，回气时间减少25%，物理攻击力增加25%。"),
			TEXT(""),
			TEXT("需要调息1秒才能施展其他技能。"),
			0,
			false),
		MakeSkillEntry(
			TEXT("skill_tianhui_bingjie"),
			TEXT("兵解"),
			TEXT("天回云舞剑"),
			TEXT("尚未领悟"),
			TEXT("技力：136\n聚气：0.5        回气：180.00"),
			TEXT("绝技，以剑为心。30秒内，所有技能的吟唱时间减少50%，同时法术攻击力增加252~421，远程攻击技能的射程增加8；无法与其他绝技共存；下一次七曜人寰诀变为瞬发。"),
			TEXT(""),
			TEXT("需要调息1秒才能施展其他技能。"),
			0,
			false),
		MakeSkillEntry(
			TEXT("skill_tianhui_passive"),
			TEXT("天回云舞剑"),
			TEXT("天回云舞剑"),
			TEXT("当前被动技能效果"),
			TEXT("当前被动技能效果：装备剑类武器时，最小物理攻击力增加0"),
			TEXT("装备剑类武器时，最小物理攻击力增加0。"),
			TEXT(""),
			TEXT("装备剑类武器时生效。"),
			1,
			true,
			true)
	};
	Categories.Add(SwordDance);

	FSkillPanelCategoryData SwordControl;
	SwordControl.CategoryName = TEXT("御剑术");
	SwordControl.IconSkillId = TEXT("skill_yujian_art");
	SwordControl.Skills = {
		MakeSkillEntry(
			TEXT("skill_daosheng_fire"),
			TEXT("道生火"),
			TEXT("初窥门径"),
			TEXT(""),
			TEXT("技力：12        射程：30\n聚气：瞬间施放    回气：30.00\n伤害类型：火      威力：100%"),
			TEXT("御剑术。驱使匣中仙剑，引动地灵真火，造成12~21点火系伤害。并在20秒内产生15点持续烧伤。"),
			TEXT(""),
			TEXT("需要调息1.5秒才能施展其他技能\n需要装备[剑匣]才能施展。"),
			1,
			true),
		MakeSkillEntry(
			TEXT("skill_shangshan_water"),
			TEXT("上善若水"),
			TEXT(""),
			TEXT(""),
			TEXT("聚气：瞬间施放    回气：30.00"),
			TEXT("驱使匣中仙剑，引动水润之力，对目标范围20米内的非敌方角色回复，获得上善若水的状态（真诀：每5秒恢复45点技力值）"),
			TEXT(""),
			TEXT("需要调息1.5秒才能施展其他技能"),
			0,
			true),
		MakeSkillEntry(
			TEXT("skill_yougui_wuwu"),
			TEXT("有归于无"),
			TEXT(""),
			TEXT(""),
			TEXT("技力：29\n聚气：瞬间施放    回气：25.00\n伤害类型：风      威力：70%"),
			TEXT("御剑术。驱使匣中仙剑，引动元气风旋，造成72~120点风系伤害。并能清除16级以下角色的随机2个正面状态，该效果对高级角色发动几率会降低。"),
			TEXT(""),
			TEXT("需要调息1.5秒才能施展其他技能\n需要装备[剑匣]才能施展。"),
			0,
			true),
		MakeSkillEntry(
			TEXT("skill_quze_quan"),
			TEXT("曲则全"),
			TEXT(""),
			TEXT(""),
			TEXT("技力：69\n聚气：瞬间施放    回气：30.00"),
			TEXT("真诀。对物理伤害化解力提升112。"),
			TEXT(""),
			TEXT("需要调息2秒才能施展其他技能"),
			0,
			true),
		MakeSkillEntry(
			TEXT("skill_shen_zizai"),
			TEXT("身自在"),
			TEXT(""),
			TEXT(""),
			TEXT("技力：69\n聚气：瞬间施放    回气：30.00"),
			TEXT("轻功。移动速度上升26%，免疫“定身”状态，并自动解除“缠速”状态，该状态下不会触发陷阱（无法与“浮劲”外其他轻功共存），回避力增加98。"),
			TEXT(""),
			TEXT("需要调息1秒才能施展其他技能"),
			0,
			true),
		MakeSkillEntry(
			TEXT("skill_guan_qimiao"),
			TEXT("观其妙"),
			TEXT(""),
			TEXT(""),
			TEXT("技力：129\n聚气：瞬间施放    回气：180.00\n威力：65%"),
			TEXT("究极御剑法术。匣中仙剑每5秒将自动攻击离主人最近的敌人，增加186~310点伤害，持续时间45秒。每次攻击可以让对方进入持续时间3秒的混乱状态（状态命中力：370 和3秒的噩运状态（状态命中力：925）。"),
			TEXT("混乱：角色不受控制地在四周走动，无法使用正面技能，受到伤害后解除\n噩运：会心一击力下降597"),
			TEXT("需要调息1.5秒才能施展其他技能\n需要装备[剑匣]才能施展。"),
			1,
			true),
		MakeSkillEntry(
			TEXT("skill_yujian_art"),
			TEXT("御剑术"),
			TEXT(""),
			TEXT(""),
			TEXT(""),
			TEXT("当前被动技能效果：物理防御力增加2"),
			TEXT(""),
			TEXT(""),
			1,
			true,
			true)
	};
	Categories.Add(SwordControl);

	FSkillPanelCategoryData HeartSword;
	HeartSword.CategoryName = TEXT("仙心弈剑诀");
	HeartSword.IconSkillId = TEXT("skill_xianxin_sword_art");
	HeartSword.Skills = {
		MakeSkillEntry(TEXT("skill_xianxin_sword_art"), TEXT("仙心弈剑诀"), TEXT("初窥门径"), TEXT("初窥门径"), TEXT("技力：12    回气：1.50"), TEXT("以心御剑，形成蓝色剑气漩涡。"), TEXT(""), TEXT("需要装备[剑]才能施展。"), 1, true),
		MakeSkillEntry(TEXT("skill_clear_mind"), TEXT("凝神诀"), TEXT("未领悟"), TEXT("尚未领悟"), TEXT(""), TEXT("凝神守一，后续用于解除异常。"), TEXT(""), TEXT("需要装备[剑]才能施展。"), 0, false),
		MakeSkillEntry(TEXT("skill_moon_water"), TEXT("水月无间"), TEXT("未领悟"), TEXT("尚未领悟"), TEXT(""), TEXT("水月相映，后续用于闪避反击。"), TEXT(""), TEXT("需要装备[剑]才能施展。"), 0, false)
	};
	Categories.Add(HeartSword);
}

void USkillPanelWidget::InitializeChildWidgets()
{
	if (SkillCatalogPane)
	{
		SchoolTabListBox = SkillCatalogPane->GetSchoolTabListBox();
		SkillList = SkillCatalogPane->GetSkillList();
		SpecialSkillEntry = SkillCatalogPane->GetSpecialSkillEntry();
	}

	if (WindowChrome)
	{
		WindowChrome->OnCloseRequested.AddUniqueDynamic(
			this, &USkillPanelWidget::OnCloseClicked);
	}

	if (DialogSideNav)
	{
		DialogSideNav->OnSelectionChanged.AddUniqueDynamic(
			this, &USkillPanelWidget::OnDialogTabSelected);
	}

	if (SkillList)
	{
		SkillList->OnSkillSelected.AddUniqueDynamic(
			this, &USkillPanelWidget::OnSkillSelected);
		SkillList->OnBindRequested.AddUniqueDynamic(
			this, &USkillPanelWidget::OnSkillBindRequested);
	}

	if (SpecialSkillEntry)
	{
		SpecialSkillEntry->OnSkillSelected.AddUniqueDynamic(
			this, &USkillPanelWidget::OnSkillSelected);
		SpecialSkillEntry->OnBindRequested.AddUniqueDynamic(
			this, &USkillPanelWidget::OnSkillBindRequested);
	}

	ConfigureDialogNavigation();
}

void USkillPanelWidget::ConfigureDialogNavigation()
{
	if (!DialogSideNav)
	{
		return;
	}

	const TArray<FDialogSideTabData> Tabs = {
		{TEXT("Faction"), FText::FromString(TEXT("门派")), true},
		{TEXT("Command"), FText::FromString(TEXT("指令")), false},
	};
	DialogSideNav->SetTabs(Tabs, TEXT("Faction"));
}

void USkillPanelWidget::RefreshCategoryButtons()
{
	SchoolTabs.Reset();
	if (!SchoolTabListBox)
	{
		return;
	}

	SchoolTabListBox->ClearChildren();
	const TSubclassOf<USkillSchoolTabWidget> SchoolTabClass =
		ResolveSchoolTabClass();
	if (!SchoolTabClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Missing WBP_SkillSchoolTab"));
		return;
	}

	for (int32 Index = 0; Index < Categories.Num(); ++Index)
	{
		const FSkillPanelCategoryData& Category = Categories[Index];
		USkillSchoolTabWidget* SchoolTab = CreateWidget<USkillSchoolTabWidget>(
			GetOwningPlayer(), SchoolTabClass);
		if (!SchoolTab)
		{
			continue;
		}
		SchoolTab->SetCategoryData(
			Index,
			FText::FromString(Category.CategoryName),
			LoadSkillIcon(Category.IconSkillId),
			Index == ActiveCategoryIndex);
		SchoolTab->OnSchoolSelected.AddUniqueDynamic(
			this, &USkillPanelWidget::OnSchoolSelected);
		if (UVerticalBoxSlot* ItemSlot = SchoolTabListBox->AddChildToVerticalBox(SchoolTab))
		{
			ItemSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
			ItemSlot->SetHorizontalAlignment(HAlign_Fill);
		}
		SchoolTabs.Add(SchoolTab);
	}
}

void USkillPanelWidget::RefreshSkillList()
{
	if (!Categories.IsValidIndex(ActiveCategoryIndex))
	{
		return;
	}

	const FSkillPanelCategoryData& Category = Categories[ActiveCategoryIndex];
	SelectedSkillIndex = FMath::Clamp(
		SelectedSkillIndex, 0, FMath::Max(0, Category.Skills.Num() - 1));
	const FString SelectedSkillId = Category.Skills.IsValidIndex(SelectedSkillIndex)
		? Category.Skills[SelectedSkillIndex].SkillId : FString();
	const int32 RegularSkillCount = FMath::Max(0, Category.Skills.Num() - 1);
	TArray<FSkillPanelEntryData> RegularSkills;
	TArray<UTexture2D*> RegularIcons;
	RegularSkills.Reserve(RegularSkillCount);
	RegularIcons.Reserve(RegularSkillCount);
	for (int32 Index = 0; Index < RegularSkillCount; ++Index)
	{
		FSkillPanelEntryData DisplayEntry = Category.Skills[Index];
		DisplayEntry.DisplayName = GetConfiguredSkillName(DisplayEntry);
		RegularSkills.Add(DisplayEntry);
		RegularIcons.Add(LoadSkillIcon(DisplayEntry.SkillId));
	}

	if (SkillList)
	{
		SkillList->SetSkills(RegularSkills, RegularIcons, SelectedSkillId);
		const TArray<TObjectPtr<USkillListEntryWidget>>& EntryWidgets =
			SkillList->GetEntryWidgets();
		for (int32 Index = 0; Index < EntryWidgets.Num()
			&& Index < RegularSkills.Num(); ++Index)
		{
			if (EntryWidgets[Index])
			{
				EntryWidgets[Index]->SetToolTip(
					BuildSkillTooltip(RegularSkills[Index]));
			}
		}
	}

	if (SpecialSkillEntry)
	{
		if (Category.Skills.IsEmpty())
		{
			SpecialSkillEntry->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			FSkillPanelEntryData SpecialEntry = Category.Skills.Last();
			SpecialEntry.DisplayName = GetConfiguredSkillName(SpecialEntry);
			SpecialSkillEntry->SetVisibility(ESlateVisibility::Visible);
			SpecialSkillEntry->SetEntryData(
				SpecialEntry,
				LoadSkillIcon(SpecialEntry.SkillId),
				SpecialEntry.SkillId == SelectedSkillId);
			SpecialSkillEntry->SetToolTip(BuildSkillTooltip(SpecialEntry));
		}
	}

	if (SkillPointText)
	{
		// Skill points are not part of the authoritative client snapshot yet.
		// Keep the layout visible without presenting a fabricated runtime value.
		SkillPointText->SetText(FText::FromString(TEXT("--")));
	}
	RefreshSkillSelection();
}

void USkillPanelWidget::RefreshSkillSelection()
{
	if (!Categories.IsValidIndex(ActiveCategoryIndex))
	{
		return;
	}

	const FSkillPanelCategoryData& Category = Categories[ActiveCategoryIndex];
	if (Category.Skills.IsEmpty())
	{
		return;
	}

	SelectedSkillIndex = FMath::Clamp(
		SelectedSkillIndex, 0, Category.Skills.Num() - 1);
	const FString SelectedSkillId = Category.Skills[SelectedSkillIndex].SkillId;
	if (SkillList)
	{
		SkillList->SetSelectedSkill(SelectedSkillId);
	}
	if (SpecialSkillEntry)
	{
		SpecialSkillEntry->SetSelected(
			SpecialSkillEntry->GetSkillId() == SelectedSkillId);
	}

	if (SkillDetail)
	{
		FSkillPanelEntryData DisplayEntry = Category.Skills[SelectedSkillIndex];
		DisplayEntry.DisplayName = GetConfiguredSkillName(DisplayEntry);
		SkillDetail->SetEntryData(DisplayEntry);
	}
}

UWidget* USkillPanelWidget::BuildSkillTooltip(const FSkillPanelEntryData& SkillEntry)
{
	if (!TooltipWidgetClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Missing WBP_RPGTooltip"));
		return nullptr;
	}

	UUserWidget* TooltipWidget = CreateWidget<UUserWidget>(
		GetOwningPlayer(), TooltipWidgetClass);
	USizeBox* TooltipSize = TooltipWidget
		? Cast<USizeBox>(TooltipWidget->GetWidgetFromName(TEXT("TooltipSizeBox")))
		: nullptr;
	UVerticalBox* TooltipBox = TooltipWidget
		? Cast<UVerticalBox>(TooltipWidget->GetWidgetFromName(TEXT("ContentBox")))
		: nullptr;
	if (!TooltipWidget || !TooltipWidget->WidgetTree || !TooltipSize || !TooltipBox)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] WBP_RPGTooltip has an invalid widget tree"));
		return nullptr;
	}

	const float ResolvedWidth = FMath::Max(80.0f, TooltipWidth);
	TooltipSize->SetWidthOverride(ResolvedWidth);
	if (bAutoSizeTooltipHeight)
	{
		TooltipSize->ClearHeightOverride();
	}
	else
	{
		TooltipSize->SetHeightOverride(FMath::Max(24.0f, TooltipHeight));
	}

	if (UOverlaySlot* ContentSlot = Cast<UOverlaySlot>(TooltipBox->Slot))
	{
		ContentSlot->SetPadding(TooltipContentPadding);
		ContentSlot->SetHorizontalAlignment(HAlign_Fill);
		ContentSlot->SetVerticalAlignment(VAlign_Fill);
	}

	TooltipBox->ClearChildren();
	const float WrapTextAt = FMath::Max(
		32.0f,
		ResolvedWidth - TooltipContentPadding.Left - TooltipContentPadding.Right);
	AddTooltipLine(
		TooltipWidget->WidgetTree,
		TooltipBox,
		GetConfiguredSkillName(SkillEntry),
		15,
		TooltipTitleColor,
		WrapTextAt,
		3.0f);
	AddTooltipLine(
		TooltipWidget->WidgetTree,
		TooltipBox,
		SkillEntry.RankText,
		10,
		TooltipAlertColor,
		WrapTextAt,
		1.0f);
	AddTooltipLine(
		TooltipWidget->WidgetTree,
		TooltipBox,
		SkillEntry.StatsText,
		10,
		TooltipBodyColor,
		WrapTextAt);
	AddTooltipLine(
		TooltipWidget->WidgetTree,
		TooltipBox,
		SkillEntry.MainDescription,
		10,
		SkillEntry.bPassive
			? FLinearColor(0.35f, 1.0f, 0.32f, 1.0f)
			: TooltipBodyColor,
		WrapTextAt);
	AddTooltipLine(
		TooltipWidget->WidgetTree,
		TooltipBox,
		SkillEntry.DetailDescription,
		10,
		TooltipBodyColor,
		WrapTextAt);
	AddTooltipLine(
		TooltipWidget->WidgetTree,
		TooltipBox,
		SkillEntry.RequirementText,
		10,
		TooltipAlertColor,
		WrapTextAt);
	AddTooltipLine(
		TooltipWidget->WidgetTree,
		TooltipBox,
		SkillEntry.HintText,
		10,
		TooltipAlertColor,
		WrapTextAt);
	return TooltipWidget;
}

UTexture2D* USkillPanelWidget::LoadSkillIcon(const FString& SkillId) const
{
	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const UConfigManager* ConfigManager = GameInstance ? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const FSkillConfigRow* SkillConfig = ConfigManager ? ConfigManager->GetSkillConfig(SkillId) : nullptr;
	if (!SkillConfig || SkillConfig->IconTexturePath.IsEmpty())
	{
		return nullptr;
	}

	return Cast<UTexture2D>(StaticLoadObject(UTexture2D::StaticClass(), nullptr, *SkillConfig->IconTexturePath));
}

FString USkillPanelWidget::GetConfiguredSkillName(const FSkillPanelEntryData& SkillEntry) const
{
	const UWorld* World = GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const UConfigManager* ConfigManager = GameInstance ? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const FSkillConfigRow* SkillConfig = ConfigManager ? ConfigManager->GetSkillConfig(SkillEntry.SkillId) : nullptr;
	return SkillConfig && !SkillConfig->DisplayName.IsEmpty() ? SkillConfig->DisplayName : SkillEntry.DisplayName;
}

USkillComponent* USkillPanelWidget::GetOwningSkillComponent() const
{
	const APlayerCharacter* Player = Cast<APlayerCharacter>(GetOwningPlayerPawn());
	return Player ? Player->GetSkillComponent() : nullptr;
}

TSubclassOf<USkillSchoolTabWidget> USkillPanelWidget::ResolveSchoolTabClass() const
{
	static const FSoftClassPath ClassPath(
		TEXT("/Game/GameClient/UI/Skills/Widgets/"
			"WBP_SkillSchoolTab.WBP_SkillSchoolTab_C"));
	return Cast<UClass>(ClassPath.TryLoad());
}

void USkillPanelWidget::BindSkillToActionBar(const int64 NumericSkillId)
{
	if (NumericSkillId <= 0)
	{
		return;
	}

	USkillComponent* Skills = GetOwningSkillComponent();
	if (!Skills)
	{
		return;
	}

	int32 FirstEmptySlot = INDEX_NONE;
	for (int32 SlotIndex = 0; SlotIndex < 10; ++SlotIndex)
	{
		FMMOClientActionBarSlot ActionBarSlot;
		if (!Skills->GetActionBarSlot(SlotIndex, ActionBarSlot) || ActionBarSlot.SkillId <= 0)
		{
			if (FirstEmptySlot == INDEX_NONE)
			{
				FirstEmptySlot = SlotIndex;
			}
			continue;
		}
		if (ActionBarSlot.SkillId == NumericSkillId)
		{
			return;
		}
	}

	const int32 TargetSlot = FirstEmptySlot != INDEX_NONE
		? FirstEmptySlot : FMath::Clamp(NextReplacementSlot, 0, 9);
	if (Skills->BindSkillToActionBar(TargetSlot, NumericSkillId)
		&& FirstEmptySlot == INDEX_NONE)
	{
		NextReplacementSlot = (TargetSlot + 1) % 10;
	}
}

void USkillPanelWidget::OnAuthoritativeSkillStateChanged()
{
	const int32 PreviousCategory = ActiveCategoryIndex;
	FString PreviousSkillId;
	if (Categories.IsValidIndex(ActiveCategoryIndex)
		&& Categories[ActiveCategoryIndex].Skills.IsValidIndex(SelectedSkillIndex))
	{
		PreviousSkillId =
			Categories[ActiveCategoryIndex].Skills[SelectedSkillIndex].SkillId;
	}

	BuildCategoryData();
	if (!Categories.IsEmpty())
	{
		ActiveCategoryIndex = FMath::Clamp(
			PreviousCategory, 0, Categories.Num() - 1);
		SelectedSkillIndex = 0;
		if (!PreviousSkillId.IsEmpty())
		{
			const int32 PreservedIndex =
				Categories[ActiveCategoryIndex].Skills.IndexOfByPredicate(
					[&PreviousSkillId](const FSkillPanelEntryData& Entry)
					{
						return Entry.SkillId == PreviousSkillId;
					});
			if (PreservedIndex != INDEX_NONE)
			{
				SelectedSkillIndex = PreservedIndex;
			}
		}
		RefreshCategoryButtons();
		RefreshSkillList();
	}
}

void USkillPanelWidget::OnSchoolSelected(const int32 CategoryIndex)
{
	OpenCategory(CategoryIndex);
}

void USkillPanelWidget::OnDialogTabSelected(const FName TabId)
{
	// Only the faction page currently has authoritative data. Other tabs remain
	// visible in the reusable navigation model but disabled until their pages exist.
	if (TabId == TEXT("Faction"))
	{
		RefreshCategoryButtons();
		RefreshSkillList();
	}
}

void USkillPanelWidget::OnSkillSelected(const FString SkillId)
{
	if (!Categories.IsValidIndex(ActiveCategoryIndex))
	{
		return;
	}

	const int32 FoundIndex = Categories[ActiveCategoryIndex].Skills.IndexOfByPredicate(
		[&SkillId](const FSkillPanelEntryData& Entry)
		{
			return Entry.SkillId == SkillId;
		});
	if (FoundIndex != INDEX_NONE)
	{
		SelectedSkillIndex = FoundIndex;
		RefreshSkillSelection();
	}
}

void USkillPanelWidget::OnSkillBindRequested(const int64 NumericSkillId)
{
	BindSkillToActionBar(NumericSkillId);
}

void USkillPanelWidget::OnCloseClicked()
{
	SetVisibility(ESlateVisibility::Collapsed);
	if (APlayerController* PlayerController = GetOwningPlayer())
	{
		PlayerController->bShowMouseCursor = false;
		PlayerController->SetInputMode(FInputModeGameOnly());
	}
}
