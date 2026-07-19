#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/SkillPanelTypes.h"
#include "SkillListEntryWidget.generated.h"

class UBorder;
class UButton;
class USkillIconSlotWidget;
class UTextBlock;
class UTexture2D;
enum class ESkillIconSlotVisualState : uint8;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnSkillEntrySelected,
	FString,
	SkillId);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnSkillBindRequested,
	int64,
	NumericSkillId);

UCLASS()
class GAMECLIENT_API USkillListEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetEntryData(
		const FSkillPanelEntryData& InEntry,
		UTexture2D* InIconTexture,
		bool bInSelected);

	void SetSelected(bool bInSelected);

	const FString& GetSkillId() const { return Entry.SkillId; }

	UPROPERTY(BlueprintAssignable, Category = "RPG|UI|Skills")
	FOnSkillEntrySelected OnSkillSelected;

	UPROPERTY(BlueprintAssignable, Category = "RPG|UI|Skills")
	FOnSkillBindRequested OnBindRequested;

protected:
	virtual void SynchronizeProperties() override;
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnMouseButtonDown(
		const FGeometry& InGeometry,
		const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseEnter(
		const FGeometry& InGeometry,
		const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

private:
	UFUNCTION()
	void HandleBindClicked();

	void RefreshState();
	ESkillIconSlotVisualState GetIconState() const;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UBorder> RowBorder;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<USkillIconSlotWidget> IconSlot;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> SummaryText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> LevelText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UButton> BindButton;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> IconTexture;

	FSkillPanelEntryData Entry;
	bool bSelected = false;
	bool bHovered = false;
};
