#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DialogSideTabWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnDialogSideTabClicked,
	FName,
	TabId);

UCLASS()
class GAMECLIENT_API UDialogSideTabWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetTabData(
		FName InTabId,
		const FText& InLabel,
		bool bInEnabled,
		bool bInSelected);

	void SetSelected(bool bInSelected);

	UPROPERTY(BlueprintAssignable, Category = "RPG|UI|Navigation")
	FOnDialogSideTabClicked OnTabClicked;

protected:
	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleClicked();

	UFUNCTION()
	void HandleHovered();

	UFUNCTION()
	void HandleUnhovered();

	void RefreshState();
	static FText MakeVerticalLabel(const FText& InLabel);

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Navigation", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UButton> TabButton;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Navigation", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Navigation", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UBorder> SelectionBar;

	FName TabId;
	FText Label;
	bool bEnabled = true;
	bool bSelected = false;
	bool bHovered = false;
};
