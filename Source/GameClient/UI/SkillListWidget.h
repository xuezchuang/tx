#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/SkillListEntryWidget.h"
#include "SkillListWidget.generated.h"

class UTexture2D;
class UVerticalBox;

UCLASS()
class GAMECLIENT_API USkillListWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetSkills(
		const TArray<FSkillPanelEntryData>& InSkills,
		const TArray<UTexture2D*>& InIcons,
		const FString& InSelectedSkillId);

	void SetSelectedSkill(const FString& InSelectedSkillId);
	const TArray<TObjectPtr<USkillListEntryWidget>>& GetEntryWidgets() const
	{
		return EntryWidgets;
	}

	UPROPERTY(BlueprintAssignable, Category = "RPG|UI|Skills")
	FOnSkillEntrySelected OnSkillSelected;

	UPROPERTY(BlueprintAssignable, Category = "RPG|UI|Skills")
	FOnSkillBindRequested OnBindRequested;

protected:
	virtual void SynchronizeProperties() override;

private:
	void BuildDesignTimePreview();

	UFUNCTION()
	void HandleSkillSelected(FString SkillId);

	UFUNCTION()
	void HandleBindRequested(int64 NumericSkillId);

	TSubclassOf<USkillListEntryWidget> ResolveEntryClass() const;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UVerticalBox> EntryListBox;

	UPROPERTY(EditDefaultsOnly, Category = "RPG|UI|Skills")
	TSubclassOf<USkillListEntryWidget> EntryWidgetClass;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkillListEntryWidget>> EntryWidgets;

	bool bBuildingDesignTimePreview = false;
};
