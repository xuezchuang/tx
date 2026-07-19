#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillCatalogWidget.generated.h"

class USkillListEntryWidget;
class USkillListWidget;
class USkillSchoolTabWidget;
class UTexture2D;
class UVerticalBox;

UCLASS()
class GAMECLIENT_API USkillCatalogWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UVerticalBox* GetSchoolTabListBox() const { return SchoolTabListBox; }
	USkillListWidget* GetSkillList() const { return SkillList; }
	USkillListEntryWidget* GetSpecialSkillEntry() const { return SpecialSkillEntry; }

protected:
	virtual void NativePreConstruct() override;

private:
	void BuildDesignTimePreview();
	TSubclassOf<USkillSchoolTabWidget> ResolveSchoolTabClass() const;
	UTexture2D* LoadPreviewIcon(const TCHAR* AssetPath) const;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UVerticalBox> SchoolTabListBox;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<USkillListWidget> SkillList;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Skills", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<USkillListEntryWidget> SpecialSkillEntry;
};
