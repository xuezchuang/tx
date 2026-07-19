#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WindowChromeWidget.generated.h"

class UButton;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FWindowCloseRequested);

UCLASS()
class GAMECLIENT_API UWindowChromeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UFUNCTION(BlueprintCallable, Category = "RPG|UI|Window")
	void SetWindowTitle(const FText& InTitle);

	UPROPERTY(BlueprintAssignable, Category = "RPG|UI|Window")
	FWindowCloseRequested OnCloseRequested;

private:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|UI|Window", meta = (AllowPrivateAccess = "true"))
	FText WindowTitle;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Window", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Window", meta = (BindWidgetOptional, AllowPrivateAccess = "true"))
	TObjectPtr<UButton> CloseButton;

	UFUNCTION()
	void HandleCloseClicked();
};
