#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DialogSideNavWidget.generated.h"

class UDialogSideTabWidget;
class UVerticalBox;

struct FDialogSideTabData
{
	FName TabId;
	FText Label;
	bool bEnabled = true;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnDialogSideNavSelectionChanged,
	FName,
	TabId);

UCLASS()
class GAMECLIENT_API UDialogSideNavWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetTabs(const TArray<FDialogSideTabData>& InTabs, FName InActiveTabId);

	UPROPERTY(BlueprintAssignable, Category = "RPG|UI|Navigation")
	FOnDialogSideNavSelectionChanged OnSelectionChanged;

protected:
	virtual void NativePreConstruct() override;

private:
	UFUNCTION()
	void HandleTabClicked(FName TabId);

	TSubclassOf<UDialogSideTabWidget> ResolveTabItemClass() const;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Navigation", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UVerticalBox> TabListBox;

	UPROPERTY(EditDefaultsOnly, Category = "RPG|UI|Navigation")
	TSubclassOf<UDialogSideTabWidget> TabItemClass;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UDialogSideTabWidget>> TabWidgets;

	TArray<FDialogSideTabData> Tabs;
	FName ActiveTabId;
};
