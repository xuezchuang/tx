#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkillActionBarSlotWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;

UENUM(BlueprintType)
enum class ESkillActionBarSlotContentMode : uint8
{
	RuntimeSkill UMETA(DisplayName = "Runtime Skill"),
	AuthoredStatic UMETA(DisplayName = "Authored Static")
};

UENUM()
enum class ESkillActionBarSlotVisualState : uint8
{
	Empty,
	Ready,
	Cooldown,
	Unavailable,
	Static
};

UCLASS()
class GAMECLIENT_API USkillActionBarSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	bool IsRuntimeSkillSlot() const;
	bool IsPresentationReady() const;
	void InitializeRuntimeSlot(int32 InActionBarSlotIndex, int32 InHotkeyIndex);
	bool MatchesBinding(const FString& InSkillId, int64 InNumericSkillId) const;
	void SetBinding(const FString& InSkillId, int64 InNumericSkillId, UTexture2D* InIconTexture);
	void ClearBinding();
	void ApplyRuntimeState(
		bool bHasResources,
		bool bHasAvailableCharge,
		float RemainingSeconds,
		float TotalDurationSeconds,
		int32 AvailableCharges = 1,
		int32 MaximumCharges = 1);
	const FString& GetBoundSkillId() const;
	int64 GetBoundNumericSkillId() const;

protected:
	virtual void NativePreConstruct() override;
	virtual FReply NativeOnMouseButtonDown(
		const FGeometry& InGeometry,
		const FPointerEvent& InMouseEvent) override;

private:
	void ApplyIcon(
		UTexture2D* InIconTexture,
		const FVector2D& UVMin,
		const FVector2D& UVMax);
	void RefreshAuthoredPresentation();
	void RefreshHotkey();
	void HideCooldown();
	void ShowChargeCount(int32 AvailableCharges, int32 MaximumCharges);
	void SetVisualState(ESkillActionBarSlotVisualState InVisualState);
	void SetCooldown(float RemainingSeconds, float RemainingRatio);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (AllowPrivateAccess = "true"))
	ESkillActionBarSlotContentMode ContentMode = ESkillActionBarSlotContentMode::RuntimeSkill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UTexture2D> AuthoredIcon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (AllowPrivateAccess = "true"))
	FVector2D AuthoredIconUVMin = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (AllowPrivateAccess = "true"))
	FVector2D AuthoredIconUVMax = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (AllowPrivateAccess = "true", ClampMin = "0", ClampMax = "10"))
	int32 HotkeyIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UBorder> SlotFrame;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UImage> SkillIconImage;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UBorder> CooldownOverlay;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> CooldownText;

	UPROPERTY(BlueprintReadOnly, Category = "RPG|UI|Action Bar", meta = (BindWidget, AllowPrivateAccess = "true"))
	TObjectPtr<UTextBlock> HotkeyText;

	FString BoundSkillId;
	int64 BoundNumericSkillId = 0;
	int32 ActionBarSlotIndex = INDEX_NONE;
};
