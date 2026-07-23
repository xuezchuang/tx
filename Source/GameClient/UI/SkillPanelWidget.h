#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MMO/Runtime/MMOClientBusinessTypes.h"
#include "UI/SkillPanelTypes.h"
#include "SkillPanelWidget.generated.h"

class UDialogSideNavWidget;
class USkillCatalogWidget;
class USkillDetailWidget;
class USkillListEntryWidget;
class USkillListWidget;
class USkillSchoolTabWidget;
class UWindowChromeWidget;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class UWidget;
class USkillComponent;
class APawn;
namespace mmo::skill_wire
{
	struct SkillBookMutationWireResult;
	struct SkillBookWireResult;
}

UCLASS()
class GAMECLIENT_API USkillPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	USkillPanelWidget(const FObjectInitializer& ObjectInitializer);

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintCallable, Category = "RPG|UI")
	void OpenCategory(int32 CategoryIndex);

	// Native/Blueprint hook for a future Learn/Upgrade button. The authoritative
	// skill snapshot decides whether the operation is Learn or Upgrade.
	UFUNCTION(BlueprintCallable, Category = "RPG|UI|Skills")
	int64 RequestSelectedSkillLearningOrUpgrade();

	UFUNCTION(BlueprintPure, Category = "RPG|UI|Skills")
	FString GetLastSkillMutationStatus() const { return LastSkillMutationStatus; }

protected:
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UWindowChromeWidget> WindowChrome;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<USkillCatalogWidget> SkillCatalogPane;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> SkillPointText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UDialogSideNavWidget> DialogSideNav;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> SchoolTabListBox;

	UPROPERTY(Transient)
	TObjectPtr<USkillListWidget> SkillList;

	UPROPERTY(Transient)
	TObjectPtr<USkillListEntryWidget> SpecialSkillEntry;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<USkillDetailWidget> SkillDetail;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RPG|UI|Skills|Tooltip",
		meta = (AllowPrivateAccess = "true"))
	TSubclassOf<UUserWidget> TooltipWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RPG|UI|Skills|Tooltip",
		meta = (AllowPrivateAccess = "true", ClampMin = "80.0", UIMin = "80.0"))
	float TooltipWidth = 324.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RPG|UI|Skills|Tooltip",
		meta = (AllowPrivateAccess = "true"))
	bool bAutoSizeTooltipHeight = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RPG|UI|Skills|Tooltip",
		meta = (AllowPrivateAccess = "true", ClampMin = "24.0", UIMin = "24.0",
			EditCondition = "!bAutoSizeTooltipHeight", EditConditionHides))
	float TooltipHeight = 180.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RPG|UI|Skills|Tooltip",
		meta = (AllowPrivateAccess = "true"))
	FMargin TooltipContentPadding = FMargin(16.0f, 14.0f, 16.0f, 12.0f);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkillSchoolTabWidget>> SchoolTabs;

	TArray<FSkillPanelCategoryData> Categories;
	int32 ActiveCategoryIndex = 0;
	int32 SelectedSkillIndex = 0;
	int32 NextReplacementSlot = 0;
	int64 LastSkillMutationNumericId = 0;
	int32 AwaitedSkillMutationLevel = 0;
	uint64 AwaitedSkillMutationRequestId = 0;
	uint64 AwaitedSkillBookRequestIdFloor = 0;
	int64 AwaitedSkillBookRevision = 0;
	int64 AwaitedSkillMutationSessionEpoch = 0;
	int64 AwaitedSkillMutationCharacterId = 0;
	bool bAwaitingSkillMutationSnapshot = false;
	FString LastSkillMutationStatus;
	TWeakObjectPtr<USkillComponent> BoundSkillComponent;
	FDelegateHandle SkillBookMutationResultHandle;
	FDelegateHandle SkillBookSnapshotAppliedHandle;

	void BuildCategoryData();
	void InitializeChildWidgets();
	void ConfigureDialogNavigation();
	void RefreshCategoryButtons();
	void RefreshSkillList();
	void RefreshSkillSelection();
	UWidget* BuildSkillTooltip(const FSkillPanelEntryData& SkillEntry);
	UTexture2D* LoadSkillIcon(const FString& SkillId) const;
	FString GetConfiguredSkillName(const FSkillPanelEntryData& SkillEntry) const;
	USkillComponent* GetOwningSkillComponent() const;
	void RefreshOwningSkillComponentBinding();
	void BindSkillToActionBar(int64 NumericSkillId);
	void HandleSkillBookMutationResult(
		const mmo::skill_wire::SkillBookMutationWireResult& Result);
	void HandleSkillBookSnapshotApplied(
		const mmo::skill_wire::SkillBookWireResult& Result);
	void ClearSkillMutationAwaitState();
	TSubclassOf<USkillSchoolTabWidget> ResolveSchoolTabClass() const;

	UFUNCTION()
	void OnAuthoritativeSkillStateChanged();

	UFUNCTION()
	void OnMMORuntimeReset(EMMOClientResetReason Reason, int64 NewSessionEpoch);

	UFUNCTION()
	void OnOwningPawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void OnSchoolSelected(int32 CategoryIndex);

	UFUNCTION()
	void OnDialogTabSelected(FName TabId);

	UFUNCTION()
	void OnSkillSelected(FString SkillId);

	UFUNCTION()
	void OnSkillBindRequested(int64 NumericSkillId);

	UFUNCTION()
	void OnCloseClicked();
};
