#include "UI/SkillPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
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

namespace
{
const FVector2D PanelPosition(32.0f, 48.0f);
const FVector2D PanelSize(430.0f, 560.0f);
const FLinearColor PanelColor(0.025f, 0.055f, 0.075f, 0.92f);
const FLinearColor HeaderColor(0.08f, 0.12f, 0.24f, 0.96f);
const FLinearColor RowColor(0.12f, 0.17f, 0.20f, 0.42f);
const FLinearColor RowLockedColor(0.035f, 0.055f, 0.065f, 0.30f);
const FLinearColor AccentBlue(0.15f, 0.58f, 0.95f, 1.0f);
const FLinearColor AccentOrange(1.0f, 0.48f, 0.08f, 1.0f);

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
	bool bPassive = false)
{
	FSkillPanelEntryData Entry;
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

void AddTooltipLine(UWidgetTree* Tree, UVerticalBox* Box, const FString& Text, int32 Size, const FLinearColor& Color)
{
	if (!Tree || !Box || Text.IsEmpty())
	{
		return;
	}

	UTextBlock* Line = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Line->SetText(SkillText(Text));
	Line->SetAutoWrapText(true);
	Line->SetWrapTextAt(310.0f);
	SetTextStyle(Line, Size, Color);
	Box->AddChildToVerticalBox(Line);
	if (UVerticalBoxSlot* LineSlot = Cast<UVerticalBoxSlot>(Line->Slot))
	{
		LineSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	}
}
}

void USkillPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();

	SetIsFocusable(true);
	OpenCategory(1);
}

TSharedRef<SWidget> USkillPanelWidget::RebuildWidget()
{
	if (!bWidgetTreeBuilt)
	{
		BuildCategoryData();
		BuildWidgetTree();
		bWidgetTreeBuilt = true;
	}

	return Super::RebuildWidget();
}

FReply USkillPanelWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::P || InKeyEvent.GetKey() == EKeys::Escape)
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
	RefreshCategoryButtons();
	RefreshSkillList();
}

void USkillPanelWidget::BuildCategoryData()
{
	Categories.Reset();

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

void USkillPanelWidget::BuildWidgetTree()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}

	if (!WidgetTree)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Skill panel has no WidgetTree"));
		return;
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SkillPanelRoot"));
	WidgetTree->RootWidget = RootCanvas;

	UCanvasPanel* PanelCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SkillPanelCanvas"));
	RootCanvas->AddChild(PanelCanvas);
	if (UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(PanelCanvas->Slot))
	{
		PanelSlot->SetAnchors(FAnchors(0.0f, 0.0f));
		PanelSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		PanelSlot->SetPosition(PanelPosition);
		PanelSlot->SetSize(PanelSize);
	}

	PanelFrameImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SkillPanelFrameImage"));
	if (UTexture2D* PanelFrameTexture = LoadPanelFrameTexture())
	{
		PanelFrameImage->SetBrushFromTexture(PanelFrameTexture, true);
	}
	else
	{
		PanelFrameImage->SetColorAndOpacity(PanelColor);
	}
	PanelCanvas->AddChild(PanelFrameImage);
	if (UCanvasPanelSlot* FrameSlot = Cast<UCanvasPanelSlot>(PanelFrameImage->Slot))
	{
		FrameSlot->SetPosition(FVector2D::ZeroVector);
		FrameSlot->SetSize(PanelSize);
	}

	UTextBlock* TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SkillPanelTitle"));
	TitleText->SetText(SkillText(TEXT("技能")));
	SetTextStyle(TitleText, 25, FLinearColor(0.78f, 0.88f, 1.0f, 1.0f));
	TitleText->SetShadowOffset(FVector2D(1.2f, 1.2f));
	TitleText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
	PanelCanvas->AddChild(TitleText);
	if (UCanvasPanelSlot* TitleSlot = Cast<UCanvasPanelSlot>(TitleText->Slot))
	{
		TitleSlot->SetPosition(FVector2D(38.0f, 14.0f));
		TitleSlot->SetSize(FVector2D(150.0f, 34.0f));
	}

	UButton* CloseButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("SkillPanelClose"));
	CloseButton->SetBackgroundColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.02f));
	CloseButton->OnClicked.AddDynamic(this, &USkillPanelWidget::OnCloseClicked);
	PanelCanvas->AddChild(CloseButton);
	if (UCanvasPanelSlot* CloseSlot = Cast<UCanvasPanelSlot>(CloseButton->Slot))
	{
		CloseSlot->SetPosition(FVector2D(382.0f, 12.0f));
		CloseSlot->SetSize(FVector2D(38.0f, 38.0f));
	}

	CategoryBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SkillCategoryBox"));
	PanelCanvas->AddChild(CategoryBox);
	if (UCanvasPanelSlot* CategorySlot = Cast<UCanvasPanelSlot>(CategoryBox->Slot))
	{
		CategorySlot->SetPosition(FVector2D(27.0f, 84.0f));
		CategorySlot->SetSize(FVector2D(82.0f, 285.0f));
	}

	UBorder* CategoryHeader = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SkillCategoryHeader"));
	CategoryHeader->SetBrushColor(FLinearColor(0.04f, 0.08f, 0.11f, 0.34f));
	PanelCanvas->AddChild(CategoryHeader);
	if (UCanvasPanelSlot* CategoryHeaderSlot = Cast<UCanvasPanelSlot>(CategoryHeader->Slot))
	{
		CategoryHeaderSlot->SetPosition(FVector2D(124.0f, 52.0f));
		CategoryHeaderSlot->SetSize(FVector2D(270.0f, 32.0f));
	}

	CategoryTitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SkillCategoryTitle"));
	SetTextStyle(CategoryTitleText, 19, FLinearColor(0.84f, 0.92f, 1.0f, 1.0f));
	CategoryTitleText->SetShadowOffset(FVector2D(1.0f, 1.0f));
	CategoryTitleText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
	CategoryHeader->SetContent(CategoryTitleText);

	UScrollBox* SkillScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("SkillScroll"));
	PanelCanvas->AddChild(SkillScroll);
	if (UCanvasPanelSlot* ScrollSlot = Cast<UCanvasPanelSlot>(SkillScroll->Slot))
	{
		ScrollSlot->SetPosition(FVector2D(124.0f, 90.0f));
		ScrollSlot->SetSize(FVector2D(275.0f, 394.0f));
	}

	SkillListBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SkillListBox"));
	SkillScroll->AddChild(SkillListBox);

	UHorizontalBox* FooterBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("SkillFooter"));
	PanelCanvas->AddChild(FooterBox);
	if (UCanvasPanelSlot* FooterSlot = Cast<UCanvasPanelSlot>(FooterBox->Slot))
	{
		FooterSlot->SetPosition(FVector2D(30.0f, 498.0f));
		FooterSlot->SetSize(FVector2D(365.0f, 34.0f));
	}

	UTextBlock* SkillPointLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SkillPointLabel"));
	SkillPointLabel->SetText(SkillText(TEXT("技能点")));
	SetTextStyle(SkillPointLabel, 16, FLinearColor::White);
	FooterBox->AddChildToHorizontalBox(SkillPointLabel);

	SkillPointText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("SkillPointText"));
	SkillPointText->SetText(SkillText(TEXT("  2")));
	SetTextStyle(SkillPointText, 16, FLinearColor(0.35f, 1.0f, 0.72f, 1.0f));
	FooterBox->AddChildToHorizontalBox(SkillPointText);
}

void USkillPanelWidget::RefreshCategoryButtons()
{
	if (!CategoryBox)
	{
		return;
	}

	CategoryBox->ClearChildren();
	for (int32 Index = 0; Index < Categories.Num(); ++Index)
	{
		AddCategoryButton(Index);
	}
}

void USkillPanelWidget::RefreshSkillList()
{
	if (!SkillListBox || !CategoryTitleText || !Categories.IsValidIndex(ActiveCategoryIndex))
	{
		return;
	}

	const FSkillPanelCategoryData& Category = Categories[ActiveCategoryIndex];
	CategoryTitleText->SetText(SkillText(Category.CategoryName));

	SkillListBox->ClearChildren();
	for (const FSkillPanelEntryData& SkillEntry : Category.Skills)
	{
		AddSkillRow(SkillEntry);
	}
}

void USkillPanelWidget::AddCategoryButton(int32 CategoryIndex)
{
	if (!CategoryBox || !Categories.IsValidIndex(CategoryIndex))
	{
		return;
	}

	const FSkillPanelCategoryData& Category = Categories[CategoryIndex];
	UButton* CategoryButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	CategoryButton->SetBackgroundColor(CategoryIndex == ActiveCategoryIndex ? FLinearColor(0.12f, 0.30f, 0.42f, 0.84f) : FLinearColor(0.03f, 0.06f, 0.08f, 0.52f));

	if (CategoryIndex == 0)
	{
		CategoryButton->OnClicked.AddDynamic(this, &USkillPanelWidget::OnCategoryOneClicked);
	}
	else if (CategoryIndex == 1)
	{
		CategoryButton->OnClicked.AddDynamic(this, &USkillPanelWidget::OnCategoryTwoClicked);
	}
	else if (CategoryIndex == 2)
	{
		CategoryButton->OnClicked.AddDynamic(this, &USkillPanelWidget::OnCategoryThreeClicked);
	}

	CategoryBox->AddChildToVerticalBox(CategoryButton);
	if (UVerticalBoxSlot* ButtonSlot = Cast<UVerticalBoxSlot>(CategoryButton->Slot))
	{
		ButtonSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 7.0f));
	}

	UVerticalBox* CategoryContent = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	CategoryButton->AddChild(CategoryContent);

	USizeBox* IconSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconSize->SetWidthOverride(58.0f);
	IconSize->SetHeightOverride(58.0f);
	CategoryContent->AddChildToVerticalBox(IconSize);

	UImage* IconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* IconTexture = LoadSkillIcon(Category.IconSkillId))
	{
		IconImage->SetBrushFromTexture(IconTexture, true);
	}
	IconSize->AddChild(IconImage);

	UTextBlock* CategoryText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	CategoryText->SetText(SkillText(Category.CategoryName));
	SetTextStyle(CategoryText, 12, FLinearColor::White);
	CategoryText->SetAutoWrapText(true);
	CategoryContent->AddChildToVerticalBox(CategoryText);
}

void USkillPanelWidget::AddSkillRow(const FSkillPanelEntryData& SkillEntry)
{
	if (!SkillListBox)
	{
		return;
	}

	UBorder* RowBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	RowBorder->SetBrushColor(SkillEntry.bUnlocked ? RowColor : RowLockedColor);
	RowBorder->SetToolTip(BuildSkillTooltip(SkillEntry));
	SkillListBox->AddChildToVerticalBox(RowBorder);
	if (UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(RowBorder->Slot))
	{
		RowSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	}

	UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	RowBorder->SetContent(RowBox);

	USizeBox* IconSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconSize->SetWidthOverride(42.0f);
	IconSize->SetHeightOverride(42.0f);
	RowBox->AddChildToHorizontalBox(IconSize);
	if (UHorizontalBoxSlot* IconSlot = Cast<UHorizontalBoxSlot>(IconSize->Slot))
	{
		IconSlot->SetPadding(FMargin(6.0f));
		IconSlot->SetVerticalAlignment(VAlign_Center);
	}

	UImage* IconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* IconTexture = LoadSkillIcon(SkillEntry.SkillId))
	{
		IconImage->SetBrushFromTexture(IconTexture, true);
	}
	IconImage->SetColorAndOpacity(SkillEntry.bUnlocked ? FLinearColor::White : FLinearColor(0.25f, 0.34f, 0.36f, 0.72f));
	IconSize->AddChild(IconImage);

	UVerticalBox* TextBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	RowBox->AddChildToHorizontalBox(TextBox);
	if (UHorizontalBoxSlot* TextSlot = Cast<UHorizontalBoxSlot>(TextBox->Slot))
	{
		TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TextSlot->SetVerticalAlignment(VAlign_Center);
		TextSlot->SetPadding(FMargin(0.0f, 4.0f));
	}

	UTextBlock* NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	NameText->SetText(SkillText(GetConfiguredSkillName(SkillEntry)));
	SetTextStyle(NameText, 17, SkillEntry.bUnlocked ? FLinearColor::White : FLinearColor(0.52f, 0.58f, 0.60f, 1.0f));
	NameText->SetShadowOffset(FVector2D(1.0f, 1.0f));
	NameText->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f));
	TextBox->AddChildToVerticalBox(NameText);

	UTextBlock* DescriptionText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	DescriptionText->SetText(SkillText(SkillEntry.SummaryText));
	SetTextStyle(DescriptionText, 11, SkillEntry.bUnlocked ? AccentOrange : FLinearColor(0.38f, 0.43f, 0.45f, 1.0f));
	TextBox->AddChildToVerticalBox(DescriptionText);

	UTextBlock* LevelText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	LevelText->SetText(SkillText(FString::Printf(TEXT("%d"), SkillEntry.Level)));
	SetTextStyle(LevelText, 16, SkillEntry.bUnlocked ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.55f, 1.0f));
	RowBox->AddChildToHorizontalBox(LevelText);
	if (UHorizontalBoxSlot* LevelSlot = Cast<UHorizontalBoxSlot>(LevelText->Slot))
	{
		LevelSlot->SetVerticalAlignment(VAlign_Center);
		LevelSlot->SetPadding(FMargin(4.0f, 0.0f, 8.0f, 0.0f));
	}

	UButton* AddButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	AddButton->SetIsEnabled(SkillEntry.bUnlocked);
	AddButton->SetBackgroundColor(SkillEntry.bUnlocked ? FLinearColor(0.28f, 0.33f, 0.36f, 0.95f) : FLinearColor(0.12f, 0.12f, 0.12f, 0.75f));
	RowBox->AddChildToHorizontalBox(AddButton);
	if (UHorizontalBoxSlot* AddSlot = Cast<UHorizontalBoxSlot>(AddButton->Slot))
	{
		AddSlot->SetVerticalAlignment(VAlign_Center);
		AddSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
	}

	UTextBlock* AddText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	AddText->SetText(SkillText(TEXT("+")));
	SetTextStyle(AddText, 18, FLinearColor::White);
	AddButton->AddChild(AddText);
}

UWidget* USkillPanelWidget::BuildSkillTooltip(const FSkillPanelEntryData& SkillEntry)
{
	if (!WidgetTree)
	{
		return nullptr;
	}

	UBorder* TooltipBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	TooltipBorder->SetBrushColor(FLinearColor(0.0f, 0.012f, 0.018f, 0.86f));
	TooltipBorder->SetPadding(FMargin(12.0f, 10.0f));

	USizeBox* TooltipSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	TooltipSize->SetWidthOverride(342.0f);
	TooltipBorder->SetContent(TooltipSize);

	UVerticalBox* TooltipBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TooltipSize->AddChild(TooltipBox);

	AddTooltipLine(WidgetTree, TooltipBox, GetConfiguredSkillName(SkillEntry), 18, AccentBlue);
	AddTooltipLine(WidgetTree, TooltipBox, SkillEntry.RankText, 13, FLinearColor(0.72f, 0.76f, 0.78f, 1.0f));
	AddTooltipLine(WidgetTree, TooltipBox, SkillEntry.StatsText, 13, FLinearColor::White);
	AddTooltipLine(WidgetTree, TooltipBox, SkillEntry.MainDescription, 13, SkillEntry.bPassive ? FLinearColor(0.35f, 1.0f, 0.32f, 1.0f) : AccentOrange);
	AddTooltipLine(WidgetTree, TooltipBox, SkillEntry.DetailDescription, 13, FLinearColor(0.68f, 0.70f, 0.70f, 1.0f));
	AddTooltipLine(WidgetTree, TooltipBox, SkillEntry.RequirementText, 13, FLinearColor(0.0f, 0.90f, 0.25f, 1.0f));
	AddTooltipLine(WidgetTree, TooltipBox, SkillEntry.HintText, 13, FLinearColor(0.92f, 0.92f, 0.58f, 1.0f));
	return TooltipBorder;
}

UTexture2D* USkillPanelWidget::LoadPanelFrameTexture() const
{
	static const TCHAR* PanelFramePath = TEXT("/Game/Placeholder/UI/T_SkillPanelFrame.T_SkillPanelFrame");
	return Cast<UTexture2D>(StaticLoadObject(UTexture2D::StaticClass(), nullptr, PanelFramePath));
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

void USkillPanelWidget::OnCategoryOneClicked()
{
	OpenCategory(0);
}

void USkillPanelWidget::OnCategoryTwoClicked()
{
	OpenCategory(1);
}

void USkillPanelWidget::OnCategoryThreeClicked()
{
	OpenCategory(2);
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
