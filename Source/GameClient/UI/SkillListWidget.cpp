#include "UI/SkillListWidget.h"

#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "UObject/SoftObjectPath.h"

void USkillListWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	if (IsDesignTime() && !bBuildingDesignTimePreview)
	{
		bBuildingDesignTimePreview = true;
		BuildDesignTimePreview();
		bBuildingDesignTimePreview = false;
	}
}

void USkillListWidget::BuildDesignTimePreview()
{
	const TCHAR* SkillIds[] = {
		TEXT("skill_sanyang_true_fire"),
		TEXT("skill_liuhe_cold_water"),
		TEXT("skill_wufang_gale"),
		TEXT("skill_bahuang_earth"),
		TEXT("skill_qiyao_humanity"),
		TEXT("skill_jiuxuan_heaven"),
	};
	const TCHAR* SkillNames[] = {
		TEXT("三阳真火诀"), TEXT("六合寒水诀"), TEXT("五方浩风诀"),
		TEXT("八荒地煞诀"), TEXT("七曜人寰诀"), TEXT("九玄天元诀"),
	};
	const TCHAR* SkillIcons[] = {
		TEXT("/Game/Placeholder/SkillIcons/T_Skill_SanyangTrueFire.T_Skill_SanyangTrueFire"),
		TEXT("/Game/GameClient/UI/Skills/Textures/XianxinYijianjue/Icons/T_Skill_Xianxin_LiuHeHanShuiJue.T_Skill_Xianxin_LiuHeHanShuiJue"),
		TEXT("/Game/GameClient/UI/Skills/Textures/XianxinYijianjue/Icons/T_Skill_Xianxin_WuFangHaoFengJue.T_Skill_Xianxin_WuFangHaoFengJue"),
		TEXT("/Game/GameClient/UI/Skills/Textures/XianxinYijianjue/Icons/T_Skill_Xianxin_BaHuangDiShaJue.T_Skill_Xianxin_BaHuangDiShaJue"),
		TEXT("/Game/GameClient/UI/Skills/Textures/XianxinYijianjue/Icons/T_Skill_Xianxin_QiYaoRenHuanJue.T_Skill_Xianxin_QiYaoRenHuanJue"),
		TEXT("/Game/GameClient/UI/Skills/Textures/XianxinYijianjue/Icons/T_Skill_Xianxin_JiuXuanTianYuanJue.T_Skill_Xianxin_JiuXuanTianYuanJue"),
	};
	const int32 PreviewLevels[] = {4, 3, 1, -1, -1, -1};
	const bool PreviewCanBind[] = {false, false, true, false, false, false};
	const bool PreviewDimmed[] = {false, false, false, true, true, true};

	TArray<FSkillPanelEntryData> PreviewSkills;
	TArray<UTexture2D*> PreviewIcons;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(SkillIds); ++Index)
	{
		FSkillPanelEntryData Entry;
		Entry.NumericSkillId = 11101 + Index;
		Entry.SkillId = SkillIds[Index];
		Entry.DisplayName = SkillNames[Index];
		Entry.Level = PreviewLevels[Index];
		Entry.bUnlocked = true;
		Entry.bCanBind = PreviewCanBind[Index];
		Entry.bDimmed = PreviewDimmed[Index];
		PreviewSkills.Add(MoveTemp(Entry));
		PreviewIcons.Add(Cast<UTexture2D>(StaticLoadObject(
			UTexture2D::StaticClass(), nullptr, SkillIcons[Index])));
	}

	SetSkills(PreviewSkills, PreviewIcons, TEXT(""));
}

void USkillListWidget::SetSkills(
	const TArray<FSkillPanelEntryData>& InSkills,
	const TArray<UTexture2D*>& InIcons,
	const FString& InSelectedSkillId)
{
	EntryWidgets.Reset();
	UVerticalBox* ResolvedEntryListBox = EntryListBox;
	if (!ResolvedEntryListBox)
	{
		ResolvedEntryListBox = Cast<UVerticalBox>(GetWidgetFromName(TEXT("EntryListBox")));
		EntryListBox = ResolvedEntryListBox;
	}
	if (!ResolvedEntryListBox)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Missing EntryListBox in WBP_SkillList"));
		return;
	}

	ResolvedEntryListBox->ClearChildren();
	const TSubclassOf<USkillListEntryWidget> ResolvedClass = ResolveEntryClass();
	if (!ResolvedClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] Missing WBP_SkillEntry"));
		return;
	}

	for (int32 Index = 0; Index < InSkills.Num(); ++Index)
	{
		USkillListEntryWidget* Item = CreateWidget<USkillListEntryWidget>(
			this, ResolvedClass);
		if (!Item)
		{
			continue;
		}
		Item->SetEntryData(
			InSkills[Index],
			InIcons.IsValidIndex(Index) ? InIcons[Index] : nullptr,
			InSkills[Index].SkillId == InSelectedSkillId);
		Item->OnSkillSelected.AddUniqueDynamic(
			this, &USkillListWidget::HandleSkillSelected);
		Item->OnBindRequested.AddUniqueDynamic(
			this, &USkillListWidget::HandleBindRequested);
		if (UVerticalBoxSlot* ItemSlot = ResolvedEntryListBox->AddChildToVerticalBox(Item))
		{
			ItemSlot->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			ItemSlot->SetPadding(FMargin(0.0f));
			ItemSlot->SetHorizontalAlignment(HAlign_Fill);
			ItemSlot->SetVerticalAlignment(VAlign_Fill);
		}
		EntryWidgets.Add(Item);
	}
	ResolvedEntryListBox->InvalidateLayoutAndVolatility();
	ResolvedEntryListBox->ForceLayoutPrepass();
}

void USkillListWidget::SetSelectedSkill(const FString& InSelectedSkillId)
{
	for (USkillListEntryWidget* Item : EntryWidgets)
	{
		if (Item)
		{
			Item->SetSelected(Item->GetSkillId() == InSelectedSkillId);
		}
	}
}

void USkillListWidget::HandleSkillSelected(const FString SkillId)
{
	SetSelectedSkill(SkillId);
	OnSkillSelected.Broadcast(SkillId);
}

void USkillListWidget::HandleBindRequested(const int64 NumericSkillId)
{
	OnBindRequested.Broadcast(NumericSkillId);
}

TSubclassOf<USkillListEntryWidget> USkillListWidget::ResolveEntryClass() const
{
	if (EntryWidgetClass)
	{
		return EntryWidgetClass;
	}
	static const FSoftClassPath ClassPath(
		TEXT("/Game/GameClient/UI/Skills/Widgets/"
			"WBP_SkillEntry.WBP_SkillEntry_C"));
	return Cast<UClass>(ClassPath.TryLoad());
}
