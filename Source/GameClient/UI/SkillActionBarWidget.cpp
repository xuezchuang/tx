#include "UI/SkillActionBarWidget.h"

#include "Attributes/AttributeComponent.h"
#include "Character/PlayerCharacter.h"
#include "Config/ConfigManager.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/Widget.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "MMO/Runtime/MMOClientBusinessSubsystem.h"
#include "Network/MMONetworkSubsystem.h"
#include "Skill/SkillComponent.h"
#include "UI/SkillActionBarExperienceWidget.h"
#include "UI/SkillActionBarCenterControlWidget.h"
#include "UI/SkillActionBarRuntimePresentation.h"
#include "UI/SkillActionBarSlotWidget.h"

namespace
{
	constexpr int32 FloatingSkillBarCount = 3;
	constexpr int32 FloatingSkillBarSlotCount = 10;
	const TCHAR* FloatingSkillBarConfigSection =
		TEXT("/Script/GameClient.FloatingSkillBars");

	struct FFloatingSkillBarDragState
	{
		bool bPositionInitialized = false;
		bool bWasMouseDown = false;
		bool bDragging = false;
		FVector2D GrabOffset = FVector2D::ZeroVector;
	};

	TMap<TWeakObjectPtr<USkillActionBarWidget>, FFloatingSkillBarDragState>
		FloatingSkillBarDragStates;

	int32 ResolveFloatingSkillBarIndex(const USkillActionBarWidget* Widget)
	{
		if (!Widget || !Widget->GetWidgetFromName(TEXT("DragHandle")))
		{
			return INDEX_NONE;
		}

		const FString WidgetName = Widget->GetName();
		for (int32 BarIndex = 0; BarIndex < FloatingSkillBarCount; ++BarIndex)
		{
			const FString ExpectedName = FString::Printf(
				TEXT("FloatingSkillBar%02d"), BarIndex + 1);
			if (WidgetName.Contains(ExpectedName))
			{
				return BarIndex;
			}
		}
		return INDEX_NONE;
	}

	int32 ResolveActionBarSlotIndexOffset(const USkillActionBarWidget* Widget)
	{
		const int32 BarIndex = ResolveFloatingSkillBarIndex(Widget);
		return BarIndex == INDEX_NONE ? 0 : BarIndex * FloatingSkillBarSlotCount;
	}

	FString MakeFloatingSkillBarPositionKey(const int32 BarIndex)
	{
		return FString::Printf(TEXT("Bar%02dPosition"), BarIndex + 1);
	}

	FVector2D ClampFloatingBarPosition(
		const FVector2D& Position,
		const UPanelWidget* Parent,
		const USkillActionBarWidget* Widget)
	{
		const FVector2D ParentSize = Parent
			? Parent->GetCachedGeometry().GetLocalSize() : FVector2D::ZeroVector;
		FVector2D WidgetSize = Widget
			? Widget->GetCachedGeometry().GetLocalSize() : FVector2D::ZeroVector;
		if (WidgetSize.IsNearlyZero() && Widget)
		{
			WidgetSize = Widget->GetDesiredSize();
		}
		if (ParentSize.IsNearlyZero() || WidgetSize.IsNearlyZero())
		{
			return Position;
		}

		return FVector2D(
			FMath::Clamp(Position.X, 0.0f, FMath::Max(0.0f, ParentSize.X - WidgetSize.X)),
			FMath::Clamp(Position.Y, 0.0f, FMath::Max(0.0f, ParentSize.Y - WidgetSize.Y)));
	}

	void SaveFloatingSkillBarPosition(
		const int32 BarIndex,
		const FVector2D& Position)
	{
		if (!GConfig || BarIndex == INDEX_NONE)
		{
			return;
		}
		const FString Key = MakeFloatingSkillBarPositionKey(BarIndex);
		const FString Value = Position.ToString();
		GConfig->SetString(
			FloatingSkillBarConfigSection,
			*Key,
			*Value,
			GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	void InitializeFloatingSkillBarPosition(
		USkillActionBarWidget* Widget,
		UCanvasPanelSlot* CanvasSlot,
		const int32 BarIndex,
		FFloatingSkillBarDragState& DragState)
	{
		if (DragState.bPositionInitialized || !Widget || !CanvasSlot)
		{
			return;
		}
		DragState.bPositionInitialized = true;

		FString StoredValue;
		const FString Key = MakeFloatingSkillBarPositionKey(BarIndex);
		FVector2D StoredPosition;
		if (GConfig
			&& GConfig->GetString(
				FloatingSkillBarConfigSection,
				*Key,
				StoredValue,
				GGameUserSettingsIni)
			&& StoredPosition.InitFromString(StoredValue))
		{
			CanvasSlot->SetPosition(ClampFloatingBarPosition(
				StoredPosition, Widget->GetParent(), Widget));
		}
	}

	void TickFloatingSkillBarDrag(USkillActionBarWidget* Widget)
	{
		const int32 BarIndex = ResolveFloatingSkillBarIndex(Widget);
		if (BarIndex == INDEX_NONE || !Widget)
		{
			return;
		}

		UWidget* DragHandle = Widget->GetWidgetFromName(TEXT("DragHandle"));
		UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Widget->Slot);
		UPanelWidget* Parent = Widget->GetParent();
		APlayerController* PlayerController = Widget->GetOwningPlayer();
		if (!DragHandle || !CanvasSlot || !Parent || !PlayerController
			|| !FSlateApplication::IsInitialized())
		{
			return;
		}

		FFloatingSkillBarDragState& DragState =
			FloatingSkillBarDragStates.FindOrAdd(Widget);
		InitializeFloatingSkillBarPosition(Widget, CanvasSlot, BarIndex, DragState);

		const bool bMouseDown = PlayerController->IsInputKeyDown(EKeys::LeftMouseButton);
		const FVector2D CursorAbsolute = FSlateApplication::Get().GetCursorPos();
		const FVector2D CursorInParent =
			Parent->GetCachedGeometry().AbsoluteToLocal(CursorAbsolute);

		if (bMouseDown && !DragState.bWasMouseDown
			&& DragHandle->GetCachedGeometry().IsUnderLocation(CursorAbsolute))
		{
			DragState.bDragging = true;
			DragState.GrabOffset = CursorInParent - CanvasSlot->GetPosition();
			CanvasSlot->SetZOrder(100 + BarIndex);
		}

		if (bMouseDown && DragState.bDragging)
		{
			CanvasSlot->SetPosition(ClampFloatingBarPosition(
				CursorInParent - DragState.GrabOffset, Parent, Widget));
		}
		else if (!bMouseDown && DragState.bWasMouseDown && DragState.bDragging)
		{
			DragState.bDragging = false;
			SaveFloatingSkillBarPosition(BarIndex, CanvasSlot->GetPosition());
		}

		DragState.bWasMouseDown = bMouseDown;
	}
}

void USkillActionBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	const int32 FloatingBarIndex = ResolveFloatingSkillBarIndex(this);
	if (!ResolveRuntimeSlots())
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Skill action bar requires ten typed RuntimeSlot widgets"));
		return;
	}
	if (FloatingBarIndex == INDEX_NONE)
	{
		SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		CenterControl = Cast<USkillActionBarCenterControlWidget>(
			GetWidgetFromName(TEXT("CenterControl")));
		if (CenterControl)
		{
			CenterControl->OnExpandedChanged.RemoveAll(this);
			CenterControl->OnExpandedChanged.AddUObject(
				this,
				&USkillActionBarWidget::HandleFloatingSkillBarsExpansionChanged);
		}
		HandleFloatingSkillBarsExpansionChanged(
			CenterControl && CenterControl->IsExpanded());
	}
	if (FloatingBarIndex != INDEX_NONE)
	{
		const int32 FirstSlotIndex = FloatingBarIndex * FloatingSkillBarSlotCount;
		UE_LOG(LogTemp, Log,
			TEXT("[RPG] Floating skill bar %s initialized for slots %d-%d"),
			*GetName(), FirstSlotIndex,
			FirstSlotIndex + FloatingSkillBarSlotCount - 1);
	}
	RefreshBindings();
	RefreshExperience();
}

void USkillActionBarWidget::NativeDestruct()
{
	if (CenterControl)
	{
		CenterControl->OnExpandedChanged.RemoveAll(this);
	}
	CenterControl = nullptr;
	FloatingSkillBarDragStates.Remove(this);
	Super::NativeDestruct();
}

void USkillActionBarWidget::HandleFloatingSkillBarsExpansionChanged(
	const bool bExpanded)
{
	if (ResolveFloatingSkillBarIndex(this) != INDEX_NONE)
	{
		return;
	}
	for (int32 BarIndex = 0; BarIndex < FloatingSkillBarCount; ++BarIndex)
	{
		const FName BarName(*FString::Printf(
			TEXT("FloatingSkillBar%02d"), BarIndex + 1));
		if (UWidget* FloatingBar = GetWidgetFromName(BarName))
		{
			FloatingBar->SetVisibility(bExpanded
				? ESlateVisibility::Visible
				: ESlateVisibility::Collapsed);
		}
	}
}

void USkillActionBarWidget::NativeTick(
	const FGeometry& MyGeometry,
	const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TickFloatingSkillBarDrag(this);
	// Binding changes are local presentation state and have no delegate today.
	// Poll the ten integer slots, but only touch brushes when a binding changes.
	RefreshBindings();
	RefreshExperience();
	RefreshState();
}

bool USkillActionBarWidget::ResolveRuntimeSlots()
{
	TArray<TObjectPtr<USkillActionBarSlotWidget>> ResolvedSlots;
	ResolvedSlots.Reserve(SlotCount);
	const int32 FloatingBarIndex = ResolveFloatingSkillBarIndex(this);
	const bool bHasDragHandle = GetWidgetFromName(TEXT("DragHandle")) != nullptr;
	if (bHasDragHandle && FloatingBarIndex == INDEX_NONE)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[RPG] Floating skill bar name does not identify bar 01-03: %s"),
			*GetName());
		RuntimeSlots.Reset();
		BoundPlayer.Reset();
		return false;
	}
	const int32 SlotIndexOffset = ResolveActionBarSlotIndexOffset(this);
	const bool bFloatingSkillBar = FloatingBarIndex != INDEX_NONE;
	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		const FName SlotName(*FString::Printf(TEXT("RuntimeSlot%02d"), SlotIndex + 1));
		USkillActionBarSlotWidget* SlotWidget = Cast<USkillActionBarSlotWidget>(
			GetWidgetFromName(SlotName));
		if (!SlotWidget || !SlotWidget->IsRuntimeSkillSlot()
			|| !SlotWidget->IsPresentationReady())
		{
			UE_LOG(LogTemp, Error,
				TEXT("[RPG] Action bar slot %s has an invalid class, mode, or widget contract"),
				*SlotName.ToString());
			RuntimeSlots.Reset();
			BoundPlayer.Reset();
			return false;
		}

		SlotWidget->InitializeRuntimeSlot(
			SlotIndexOffset + SlotIndex,
			bFloatingSkillBar ? 0 : SlotIndex + 1);
		SlotWidget->ClearBinding();
		ResolvedSlots.Add(SlotWidget);
	}

	RuntimeSlots = MoveTemp(ResolvedSlots);
	BoundPlayer.Reset();
	return RuntimeSlots.Num() == SlotCount;
}

void USkillActionBarWidget::RefreshBindings()
{
	APlayerController* PlayerController = GetOwningPlayer();
	APlayerCharacter* Player = PlayerController
		? Cast<APlayerCharacter>(PlayerController->GetPawn()) : nullptr;
	if (!Player || RuntimeSlots.Num() != SlotCount)
	{
		return;
	}

	const TArray<FString>& KnownSkills = Player->GetKnownSkillIds();
	const UGameInstance* GameInstance = Player->GetGameInstance();
	const UConfigManager* ConfigManager = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const UMMOClientBusinessSubsystem* Runtime = GameInstance
		? GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>() : nullptr;
	const bool bOnline = Runtime
		&& Runtime->GetSessionContext().Mode == EMMOClientRuntimeMode::Online;
	USkillComponent* Skills = Player->GetSkillComponent();
	const bool bHasAuthoritativeSkillBook = Skills
		&& Skills->IsAuthoritativeSkillBookActive();
	TArray<FString> DesiredSkillIds;
	DesiredSkillIds.SetNum(SlotCount);
	TArray<int64> DesiredNumericSkillIds;
	DesiredNumericSkillIds.SetNumZeroed(SlotCount);
	const int32 SlotIndexOffset = ResolveActionBarSlotIndexOffset(this);

	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		const int32 GlobalSlotIndex = SlotIndexOffset + SlotIndex;
		FMMOClientActionBarSlot BoundSlot;
		if (Skills && (!bOnline || bHasAuthoritativeSkillBook)
			&& Skills->GetActionBarSlot(GlobalSlotIndex, BoundSlot)
			&& BoundSlot.SkillId > 0 && ConfigManager)
		{
			if (const FYijianSkillDefinition* Skill =
				ConfigManager->GetYijianSkillConfigByNumericId(BoundSlot.SkillId))
			{
				FMMOClientLearnedSkill LearnedSkill;
				const bool bCanDisplay = !Skill->IsPassive()
					&& (!bOnline || Skills->FindLearnedSkill(
						Skill->NumericSkillId, LearnedSkill));
				if (bCanDisplay)
				{
					DesiredSkillIds[SlotIndex] = Skill->SkillId;
					DesiredNumericSkillIds[SlotIndex] = Skill->NumericSkillId;
				}
			}
		}

		if (!bOnline && DesiredSkillIds[SlotIndex].IsEmpty()
			&& KnownSkills.IsValidIndex(GlobalSlotIndex))
		{
			if (ConfigManager)
			{
				if (const FYijianSkillDefinition* Skill =
					ConfigManager->GetYijianSkillConfig(KnownSkills[GlobalSlotIndex]))
				{
					if (!Skill->IsPassive())
					{
						DesiredSkillIds[SlotIndex] = Skill->SkillId;
						DesiredNumericSkillIds[SlotIndex] = Skill->NumericSkillId;
					}
				}
			}
			else
			{
				DesiredSkillIds[SlotIndex] = KnownSkills[GlobalSlotIndex];
			}
		}
	}

	const bool bPlayerChanged = BoundPlayer.Get() != Player;
	BoundPlayer = Player;
	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		USkillActionBarSlotWidget* SlotWidget = RuntimeSlots[SlotIndex];
		if (!SlotWidget || (!bPlayerChanged && SlotWidget->MatchesBinding(
			DesiredSkillIds[SlotIndex], DesiredNumericSkillIds[SlotIndex])))
		{
			continue;
		}

		UTexture2D* Icon = nullptr;
		const FSkillConfigRow* SkillConfig = ConfigManager
			? ConfigManager->GetSkillConfig(DesiredSkillIds[SlotIndex]) : nullptr;
		if (SkillConfig && !SkillConfig->IconTexturePath.IsEmpty())
		{
			if (const TObjectPtr<UTexture2D>* CachedIcon =
				SkillIconCache.Find(SkillConfig->IconTexturePath))
			{
				Icon = CachedIcon->Get();
			}
			else
			{
				Icon = Cast<UTexture2D>(StaticLoadObject(
					UTexture2D::StaticClass(), nullptr, *SkillConfig->IconTexturePath));
				if (Icon)
				{
					SkillIconCache.Add(SkillConfig->IconTexturePath, Icon);
				}
			}
		}

		SlotWidget->SetBinding(
			DesiredSkillIds[SlotIndex],
			DesiredNumericSkillIds[SlotIndex],
			Icon);
	}
}

void USkillActionBarWidget::RefreshExperience()
{
	APlayerCharacter* Player = BoundPlayer.Get();
	const UAttributeComponent* Attributes = Player
		? Player->GetAttributeComponent() : nullptr;
	if (!ExperienceBar || !Attributes)
	{
		return;
	}

	const float ExperienceToNextLevel = static_cast<float>(
		FMath::Max(1, Attributes->GetExperienceToNextLevel()));
	const float ExperiencePercent = FMath::Clamp(
		static_cast<float>(Attributes->GetExperience()) / ExperienceToNextLevel,
		0.0f,
		1.0f);
	ExperienceBar->SetExperiencePercent(ExperiencePercent);
}

void USkillActionBarWidget::RefreshState()
{
	APlayerCharacter* Player = BoundPlayer.Get();
	if (!Player || RuntimeSlots.Num() != SlotCount)
	{
		return;
	}
	USkillComponent* Skills = Player->GetSkillComponent();
	const UAttributeComponent* Attributes = Player->GetAttributeComponent();
	const UGameInstance* GameInstance = Player->GetGameInstance();
	const UConfigManager* ConfigManager = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	if (!Skills || !Attributes || !ConfigManager)
	{
		return;
	}
	const UMMOClientBusinessSubsystem* Runtime = GameInstance
		? GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>() : nullptr;
	const bool bAuthoritativeOnline = Runtime
		&& Runtime->GetSessionContext().Mode == EMMOClientRuntimeMode::Online;
	const UMMONetworkSubsystem* Network = GameInstance
		? GameInstance->GetSubsystem<UMMONetworkSubsystem>() : nullptr;
	const bool bRuntimeAvailable = !bAuthoritativeOnline
		|| (Network && Network->IsRuntimeStreamAvailable());
	const float GlobalRemaining = bAuthoritativeOnline
		? 0.0f : Skills->GetGlobalCooldownRemaining();

	for (USkillActionBarSlotWidget* SlotWidget : RuntimeSlots)
	{
		if (!SlotWidget || SlotWidget->GetBoundSkillId().IsEmpty())
		{
			continue;
		}

		const FSkillConfigRow* Config = ConfigManager->GetSkillConfig(
			SlotWidget->GetBoundSkillId());
		if (!Config)
		{
			continue;
		}
		const FYijianSkillDefinition* RichConfig = ConfigManager->GetYijianSkillConfig(
			SlotWidget->GetBoundSkillId());
		const FYijianSkillLevelConfig* ActiveLevel = RichConfig
			? RichConfig->GetReferenceLevelDefinition() : nullptr;
		if (bAuthoritativeOnline && RichConfig)
		{
			FMMOClientLearnedSkill LearnedSkill;
			if (Skills->FindLearnedSkill(RichConfig->NumericSkillId, LearnedSkill))
			{
				if (const FYijianSkillLevelConfig* LearnedLevel =
					RichConfig->FindLevel(LearnedSkill.Level))
				{
					ActiveLevel = LearnedLevel;
				}
			}
		}
		const float SkillEnergyCost = ActiveLevel
			? static_cast<float>(ActiveLevel->SkillEnergyCost) : Config->ManaCost;
		if (bAuthoritativeOnline)
		{
			const int64 NumericSkillId = SlotWidget->GetBoundNumericSkillId() > 0
				? SlotWidget->GetBoundNumericSkillId()
				: (RichConfig ? RichConfig->NumericSkillId : 0);
			FSkillActionBarRuntimePresentationInput Input;
			Input.Readiness = Skills->EvaluateAuthoritativeSkillReadiness(
				NumericSkillId, FMath::Max(0, FMath::RoundToInt(SkillEnergyCost)));
			Input.bRuntimeStreamAvailable = bRuntimeAvailable;
			Input.SkillCooldownDurationSeconds = ActiveLevel
				? static_cast<float>(ActiveLevel->CooldownMs) / 1000.0f
				: Config->Cooldown;
			Input.GlobalCooldownDurationSeconds = ActiveLevel
				? static_cast<float>(ActiveLevel->GlobalCooldownMs) / 1000.0f
				: 0.0f;
			const FSkillActionBarRuntimePresentation Presentation =
				FSkillActionBarRuntimePresentation::Build(Input);
			SlotWidget->ApplyRuntimeState(
				Presentation.bHasUsableResources,
				Presentation.bHasAvailableCharge,
				Presentation.BlockingRemainingSeconds,
				Presentation.BlockingTotalDurationSeconds,
				Presentation.AvailableCharges,
				Presentation.MaximumCharges);
			continue;
		}

		const float SkillRemaining = Skills->GetCooldownRemaining(
			SlotWidget->GetBoundSkillId());
		const float Remaining = FMath::Max(SkillRemaining, GlobalRemaining);
		const bool bHasResources = Attributes->GetCurrentMana() >= SkillEnergyCost
			&& Attributes->GetCurrentStamina() >= Config->StaminaCost;
		float TotalDuration = ActiveLevel
			? static_cast<float>(ActiveLevel->CooldownMs) / 1000.0f
			: Config->Cooldown;
		if (GlobalRemaining >= SkillRemaining && ActiveLevel)
		{
			TotalDuration = static_cast<float>(ActiveLevel->GlobalCooldownMs) / 1000.0f;
		}
		SlotWidget->ApplyRuntimeState(
			bHasResources, true, Remaining, TotalDuration);
	}
}
