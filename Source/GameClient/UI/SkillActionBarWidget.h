#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillActionBarWidget.generated.h"

class APlayerCharacter;
class USkillActionBarCenterControlWidget;
class USkillActionBarExperienceWidget;
class USkillActionBarSlotWidget;
class UTexture2D;

UCLASS()
class GAMECLIENT_API USkillActionBarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	static constexpr int32 SlotCount = 10;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkillActionBarSlotWidget>> RuntimeSlots;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UTexture2D>> SkillIconCache;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<USkillActionBarExperienceWidget> ExperienceBar;

	UPROPERTY(Transient)
	TObjectPtr<USkillActionBarCenterControlWidget> CenterControl;

	TWeakObjectPtr<APlayerCharacter> BoundPlayer;

	bool ResolveRuntimeSlots();
	void RefreshBindings();
	void RefreshExperience();
	void RefreshState();
	void HandleFloatingSkillBarsExpansionChanged(bool bExpanded);
};
