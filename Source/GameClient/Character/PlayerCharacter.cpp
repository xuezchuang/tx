#include "Character/PlayerCharacter.h"

#include "Attributes/AttributeComponent.h"
#include "Camera/CameraComponent.h"
#include "Combat/CombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Config/ConfigManager.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Equipment/EquipmentComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Inventory/InventoryComponent.h"
#include "MMO/MMOClientIntentSubsystem.h"
#include "MMO/MMOActionBarPreferenceSubsystem.h"
#include "MMO/MMOClientMovementStateSubsystem.h"
#include "MMO/MMOCharacterGameplayStateSubsystem.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientTargetingSubsystem.h"
#include "MMO/Runtime/MMOClientBusinessSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "Misc/DateTime.h"
#include "NPC/NPCCharacter.h"
#include "Network/MMONetworkSubsystem.h"
#include "Quest/QuestComponent.h"
#include "Skill/SkillComponent.h"

namespace
{
int64 PlayerUtcNowMs()
{
	const FDateTime Now = FDateTime::UtcNow();
	return Now.ToUnixTimestamp() * 1000 + Now.GetMillisecond();
}

void AddNegateModifier(UInputMappingContext* Context, FEnhancedActionKeyMapping& Mapping)
{
	UInputModifierNegate* Negate = NewObject<UInputModifierNegate>(Context);
	Mapping.Modifiers.Add(Negate);
}

void AddSwizzleModifier(UInputMappingContext* Context, FEnhancedActionKeyMapping& Mapping)
{
	UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
	Swizzle->Order = EInputAxisSwizzle::YXZ;
	Mapping.Modifiers.Add(Swizzle);
}

bool ToClientSkillTarget(const mmo::TargetSpec& Source, FMMOClientTargetSpec& OutTarget)
{
	if (static_cast<uint8>(Source.kind) > static_cast<uint8>(mmo::TargetKind::Direction)
		|| static_cast<uint8>(Source.entity.kind) > static_cast<uint8>(mmo::EntityKind::Projectile)
		|| Source.entity.id.value > static_cast<uint64>(MAX_int64))
	{
		return false;
	}
	OutTarget = FMMOClientTargetSpec{};
	OutTarget.Kind = static_cast<EMMOClientTargetKind>(Source.kind);
	OutTarget.Entity.EntityId = static_cast<int64>(Source.entity.id.value);
	OutTarget.Entity.Kind = static_cast<EMMOClientEntityKind>(Source.entity.kind);
	OutTarget.Location = FVector(
		Source.position_centimeters.x,
		Source.position_centimeters.y,
		Source.position_centimeters.z);
	OutTarget.Direction = FVector(
		Source.direction.x, Source.direction.y, Source.direction.z);
	return true;
}

struct FLocalMMOSkillIdentity
{
	int64 CharacterId = 0;
	int64 EntityId = 0;
};

bool ResolveLocalMMOSkillIdentity(
	UGameInstance* GameInstance,
	const UMMOClientStateSubsystem* ClientState,
	FLocalMMOSkillIdentity& OutIdentity)
{
	OutIdentity = {};
	if (GameInstance)
	{
		if (const UMMOClientBusinessSubsystem* Runtime =
			GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>())
		{
			const FMMOClientSessionContext Session = Runtime->GetSessionContext();
			if (Session.Phase == EMMOClientSessionPhase::InWorld
				&& Session.CharacterId > 0 && Session.EntityId > 0)
			{
				OutIdentity.CharacterId = Session.CharacterId;
				OutIdentity.EntityId = Session.EntityId;
				return true;
			}
		}
	}
	if (ClientState && ClientState->HasAuthoritativeState())
	{
		const FMMOClientCharacterStateView& View = ClientState->GetStateViewRef();
		if (View.Character.CharacterId > 0 && View.Character.EntityId > 0)
		{
			OutIdentity.CharacterId = View.Character.CharacterId;
			OutIdentity.EntityId = View.Character.EntityId;
			return true;
		}
	}
	return false;
}
}

APlayerCharacter::APlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	CombatFaction = ECombatFaction::Player;
	CharacterConfigId = TEXT("player_local_001");

	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 540.0f, 0.0f);
	Movement->JumpZVelocity = 520.0f;
	Movement->AirControl = 0.35f;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 420.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComponent"));
	EquipmentComponent = CreateDefaultSubobject<UEquipmentComponent>(TEXT("EquipmentComponent"));
	QuestComponent = CreateDefaultSubobject<UQuestComponent>(TEXT("QuestComponent"));

	DefaultMappingContext = CreateDefaultSubobject<UInputMappingContext>(TEXT("DefaultMappingContext"));
	MoveAction = CreateDefaultSubobject<UInputAction>(TEXT("MoveAction"));
	LookAction = CreateDefaultSubobject<UInputAction>(TEXT("LookAction"));
	JumpAction = CreateDefaultSubobject<UInputAction>(TEXT("JumpAction"));
	SprintAction = CreateDefaultSubobject<UInputAction>(TEXT("SprintAction"));
	QinggongAction = CreateDefaultSubobject<UInputAction>(TEXT("QinggongAction"));
	BasicAttackAction = CreateDefaultSubobject<UInputAction>(TEXT("BasicAttackAction"));
	SkillOneAction = CreateDefaultSubobject<UInputAction>(TEXT("SkillOneAction"));
	SkillTwoAction = CreateDefaultSubobject<UInputAction>(TEXT("SkillTwoAction"));
	SkillThreeAction = CreateDefaultSubobject<UInputAction>(TEXT("SkillThreeAction"));
	InteractAction = CreateDefaultSubobject<UInputAction>(TEXT("InteractAction"));
	TargetAction = CreateDefaultSubobject<UInputAction>(TEXT("TargetAction"));

	MoveAction->ValueType = EInputActionValueType::Axis2D;
	LookAction->ValueType = EInputActionValueType::Axis2D;
	JumpAction->ValueType = EInputActionValueType::Boolean;
	SprintAction->ValueType = EInputActionValueType::Boolean;
	QinggongAction->ValueType = EInputActionValueType::Boolean;
	BasicAttackAction->ValueType = EInputActionValueType::Boolean;
	SkillOneAction->ValueType = EInputActionValueType::Boolean;
	SkillTwoAction->ValueType = EInputActionValueType::Boolean;
	SkillThreeAction->ValueType = EInputActionValueType::Boolean;
	InteractAction->ValueType = EInputActionValueType::Boolean;
	TargetAction->ValueType = EInputActionValueType::Boolean;

	KnownSkillIds.Add(TEXT("skill_tianhui_xuanyan"));
	KnownSkillIds.Add(TEXT("skill_tianhui_tingyu"));
	KnownSkillIds.Add(TEXT("skill_tianhui_liufeng"));
	KnownSkillIds.Add(TEXT("skill_tianhui_guiyuan"));
	KnownSkillIds.Add(TEXT("skill_tianhui_huanxin"));
	KnownSkillIds.Add(TEXT("skill_tianhui_bingjie"));
	KnownSkillIds.Add(TEXT("skill_daosheng_fire"));
	KnownSkillIds.Add(TEXT("skill_shangshan_water"));
	KnownSkillIds.Add(TEXT("skill_yougui_wuwu"));
	KnownSkillIds.Add(TEXT("skill_quze_quan"));

	BuildDefaultInputMapping();
}

void APlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
		{
			if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer))
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
		}
	}

	if (AttributeComponent)
	{
		AttributeComponent->InitializeAttributes(1, 140.0f, 80.0f, 18.0f, 4.0f, 520.0f, 100.0f);
	}
	BindMMOClientState();
	InitializeDefaultSkillActionBar();
}

void APlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SkillComponent)
	{
		SkillComponent->OnAuthoritativeSkillCastRequested.RemoveDynamic(
			this, &APlayerCharacter::HandleMMOSkillCastRequested);
	}
	if (UMMONetworkSubsystem* Network = MMONetworkSubsystem.Get();
		Network)
	{
		if (SkillCastResultHandle.IsValid())
		{
			Network->OnSkillCastResultReceived.Remove(SkillCastResultHandle);
			SkillCastResultHandle.Reset();
		}
		if (NetworkStateChangedHandle.IsValid())
		{
			Network->OnStateChanged.Remove(NetworkStateChangedHandle);
			NetworkStateChangedHandle.Reset();
		}
		if (RuntimeRecoveryAppliedHandle.IsValid())
		{
			Network->OnRuntimeRecoveryApplied.Remove(RuntimeRecoveryAppliedHandle);
			RuntimeRecoveryAppliedHandle.Reset();
		}
	}
	if (UMMOClientStateSubsystem* State = MMOStateSubsystem.Get())
	{
		State->OnStateChanged.RemoveDynamic(this, &APlayerCharacter::HandleMMOClientStateChanged);
	}
	if (UMMOCombatStateSubsystem* CombatState = MMOCombatStateSubsystem.Get())
	{
		CombatState->OnSkillCastsChanged.RemoveDynamic(this, &APlayerCharacter::HandleMMOSkillCastsChanged);
		CombatState->OnRuntimeResourceChanged.RemoveDynamic(
			this, &APlayerCharacter::HandleMMORuntimeResourceChanged);
		CombatState->OnRuntimeSkillCooldownChanged.RemoveDynamic(
			this, &APlayerCharacter::HandleMMORuntimeSkillCooldownChanged);
		CombatState->OnCombatStateCleared.RemoveDynamic(
			this, &APlayerCharacter::HandleMMOCombatStateCleared);
	}
	if (UMMOCharacterGameplayStateSubsystem* GameplayState = MMOGameplayStateSubsystem.Get())
	{
		GameplayState->OnSkillBookChanged.RemoveDynamic(this, &APlayerCharacter::HandleMMOSkillBookChanged);
		GameplayState->OnQuestJournalChanged.RemoveDynamic(this, &APlayerCharacter::HandleMMOQuestJournalChanged);
	}
	if (UMMOClientMovementStateSubsystem* MovementState = MMOMovementStateSubsystem.Get())
	{
		MovementState->OnLocalMovementCorrection.RemoveDynamic(
			this, &APlayerCharacter::HandleMMOLocalMovementCorrection);
	}
	MMOStateSubsystem.Reset();
	MMOCombatStateSubsystem.Reset();
	MMOGameplayStateSubsystem.Reset();
	MMOTargetingSubsystem.Reset();
	MMOMovementStateSubsystem.Reset();
	MMONetworkSubsystem.Reset();
	Super::EndPlay(EndPlayReason);
}

void APlayerCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();
	BindMMOClientState();
}

void APlayerCharacter::BindMMOClientState()
{
	if (!IsLocallyControlled()) return;
	UGameInstance* GameInstance = GetGameInstance();
	if (!GameInstance) return;
	if (!MMOStateSubsystem.IsValid())
	{
		if (UMMOClientStateSubsystem* State = GameInstance->GetSubsystem<UMMOClientStateSubsystem>())
		{
			MMOStateSubsystem = State;
			State->OnStateChanged.AddUniqueDynamic(this, &APlayerCharacter::HandleMMOClientStateChanged);
		}
	}
	if (!MMOCombatStateSubsystem.IsValid())
	{
		if (UMMOCombatStateSubsystem* CombatState = GameInstance->GetSubsystem<UMMOCombatStateSubsystem>())
		{
			MMOCombatStateSubsystem = CombatState;
			CombatState->OnSkillCastsChanged.AddUniqueDynamic(this, &APlayerCharacter::HandleMMOSkillCastsChanged);
			CombatState->OnRuntimeResourceChanged.AddUniqueDynamic(
				this, &APlayerCharacter::HandleMMORuntimeResourceChanged);
			CombatState->OnRuntimeSkillCooldownChanged.AddUniqueDynamic(
				this, &APlayerCharacter::HandleMMORuntimeSkillCooldownChanged);
			CombatState->OnCombatStateCleared.AddUniqueDynamic(
				this, &APlayerCharacter::HandleMMOCombatStateCleared);
		}
	}
	if (!MMOGameplayStateSubsystem.IsValid())
	{
		if (UMMOCharacterGameplayStateSubsystem* GameplayState =
			GameInstance->GetSubsystem<UMMOCharacterGameplayStateSubsystem>())
		{
			MMOGameplayStateSubsystem = GameplayState;
			GameplayState->OnSkillBookChanged.AddUniqueDynamic(
				this, &APlayerCharacter::HandleMMOSkillBookChanged);
			GameplayState->OnQuestJournalChanged.AddUniqueDynamic(
				this, &APlayerCharacter::HandleMMOQuestJournalChanged);
		}
	}
	if (!MMOTargetingSubsystem.IsValid())
	{
		MMOTargetingSubsystem = GameInstance->GetSubsystem<UMMOClientTargetingSubsystem>();
	}
	if (!MMOMovementStateSubsystem.IsValid())
	{
		if (UMMOClientMovementStateSubsystem* MovementState =
			GameInstance->GetSubsystem<UMMOClientMovementStateSubsystem>())
		{
			MMOMovementStateSubsystem = MovementState;
			MovementState->OnLocalMovementCorrection.AddUniqueDynamic(
				this, &APlayerCharacter::HandleMMOLocalMovementCorrection);
		}
	}
	if (!MMONetworkSubsystem.IsValid())
	{
		if (UMMONetworkSubsystem* Network = GameInstance->GetSubsystem<UMMONetworkSubsystem>())
		{
			MMONetworkSubsystem = Network;
			if (!SkillCastResultHandle.IsValid())
			{
				SkillCastResultHandle = Network->OnSkillCastResultReceived.AddUObject(
					this, &APlayerCharacter::HandleMMOSkillCastResult);
			}
			if (!NetworkStateChangedHandle.IsValid())
			{
				NetworkStateChangedHandle = Network->OnStateChanged.AddUObject(
					this, &APlayerCharacter::HandleMMONetworkStateChanged);
			}
			if (!RuntimeRecoveryAppliedHandle.IsValid())
			{
				RuntimeRecoveryAppliedHandle = Network->OnRuntimeRecoveryApplied.AddUObject(
					this, &APlayerCharacter::HandleMMORuntimeRecoveryApplied);
			}
		}
	}
	if (SkillComponent)
	{
		SkillComponent->OnAuthoritativeSkillCastRequested.AddUniqueDynamic(
			this, &APlayerCharacter::HandleMMOSkillCastRequested);
	}
	HandleMMOClientStateChanged();
	HandleMMOSkillCastsChanged(0);
	HandleMMOSkillBookChanged();
	HandleMMOQuestJournalChanged();
}

void APlayerCharacter::HandleMMOClientStateChanged()
{
	UMMOClientStateSubsystem* State = MMOStateSubsystem.Get();
	if (!State || !State->HasAuthoritativeState())
	{
		if (InventoryComponent) InventoryComponent->ClearAuthoritativeInventory();
		if (EquipmentComponent) EquipmentComponent->ClearAuthoritativeEquipment();
		if (AttributeComponent) AttributeComponent->ClearAuthoritativeProgression();
		if (CombatComponent) CombatComponent->SetAuthoritativeCombatMode(false);
		if (SkillComponent)
		{
			SkillComponent->ClearAuthoritativeSkillCastState();
		}
		if (QuestComponent) QuestComponent->ClearAuthoritativeQuestJournal();
		HandleMMOSkillBookChanged();
		return;
	}

	const FMMOClientCharacterStateView& View = State->GetStateViewRef();
	if (AttributeComponent)
	{
		AttributeComponent->ApplyAuthoritativeProgression(View.Character.Level, View.Character.Experience);
	}
	if (CombatComponent)
	{
		CombatComponent->SetAuthoritativeCombatMode(true);
	}
	if (InventoryComponent)
	{
		InventoryComponent->ApplyAuthoritativeInventory(View.InventoryContainers);
	}
	if (EquipmentComponent)
	{
		EquipmentComponent->ApplyAuthoritativeEquipment(View.EquippedItems, View.ItemInstances);
	}
	HandleMMOSkillCastsChanged(View.Character.EntityId);
	HandleMMOSkillBookChanged();
	HandleMMOQuestJournalChanged();
}

void APlayerCharacter::HandleMMOSkillCastsChanged(const int64 CasterEntityId)
{
	if (!SkillComponent) return;
	const UMMOCombatStateSubsystem* CombatState = MMOCombatStateSubsystem.Get();
	FLocalMMOSkillIdentity LocalIdentity;
	if (!CombatState || !ResolveLocalMMOSkillIdentity(
		GetGameInstance(), MMOStateSubsystem.Get(), LocalIdentity))
	{
		SkillComponent->ClearAuthoritativeSkillCastState();
		return;
	}
	if (CasterEntityId != 0 && CasterEntityId != LocalIdentity.EntityId) return;
	FMMOClientSkillCastState Cast;
	if (CombatState->FindLatestSkillCastForCaster(LocalIdentity.EntityId, Cast))
	{
		SkillComponent->ApplyAuthoritativeSkillCastState(Cast);
	}
	else
	{
		SkillComponent->ClearAuthoritativeSkillCastState();
	}
}

void APlayerCharacter::HandleMMORuntimeResourceChanged(
	const int64 EntityId, const EMMOClientResourceType ResourceType)
{
	FLocalMMOSkillIdentity LocalIdentity;
	const UMMOCombatStateSubsystem* CombatState = MMOCombatStateSubsystem.Get();
	if (!CombatState || EntityId <= 0
		|| !ResolveLocalMMOSkillIdentity(
			GetGameInstance(), MMOStateSubsystem.Get(), LocalIdentity)
		|| EntityId != LocalIdentity.EntityId)
	{
		return;
	}
	FMMOClientRuntimeResourceState Projection;
	if (CombatState->FindRuntimeResourceState(
		EntityId, ResourceType, Projection))
	{
		ApplyMMORuntimeResourceProjection(
			LocalIdentity.EntityId, Projection, AttributeComponent, SkillComponent);
	}
}

void APlayerCharacter::HandleMMORuntimeSkillCooldownChanged(const int64 SkillId)
{
	if (!SkillComponent || SkillId <= 0) return;
	const UMMOCombatStateSubsystem* CombatState = MMOCombatStateSubsystem.Get();
	FMMOClientRuntimeSkillCooldownState RuntimeCooldown;
	if (!CombatState
		|| !CombatState->FindRuntimeSkillCooldownState(SkillId, RuntimeCooldown))
	{
		return;
	}
	FLocalMMOSkillIdentity LocalIdentity;
	if (!ResolveLocalMMOSkillIdentity(
		GetGameInstance(), MMOStateSubsystem.Get(), LocalIdentity)
		|| RuntimeCooldown.Source.EntityId != LocalIdentity.EntityId)
	{
		return;
	}
	SkillComponent->ApplyAuthoritativeRuntimeCooldown(RuntimeCooldown);
}

void APlayerCharacter::HandleMMOCombatStateCleared()
{
	ClearMMORuntimeProjectionState(AttributeComponent, SkillComponent);
}

void APlayerCharacter::ClearMMORuntimeProjectionState(
	UAttributeComponent* Attributes, USkillComponent* Skills)
{
	if (Attributes)
	{
		Attributes->ClearAuthoritativeCombatSnapshot();
	}
	if (Skills)
	{
		Skills->ClearAuthoritativeSkillCastState();
		Skills->ClearAuthoritativeRuntimeCooldowns();
		Skills->ClearAuthoritativeRuntimeEnergy();
	}
}

bool APlayerCharacter::ApplyMMORuntimeResourceProjection(
	const int64 LocalEntityId,
	const FMMOClientRuntimeResourceState& Projection,
	UAttributeComponent* Attributes,
	USkillComponent* Skills)
{
	if (LocalEntityId <= 0 || Projection.Target.EntityId != LocalEntityId
		|| Projection.Target.Kind != EMMOClientEntityKind::Player
		|| !FMath::IsFinite(Projection.ValueAfter)
		|| Projection.ValueAfter < 0.0
		|| Projection.ValueAfter > static_cast<double>(MAX_flt))
	{
		return false;
	}
	const float ValueAfter = static_cast<float>(Projection.ValueAfter);
	switch (Projection.ResourceType)
	{
	case EMMOClientResourceType::Health:
		if (!Attributes) return false;
		Attributes->ApplyAuthoritativeHealthCurrent(ValueAfter);
		return true;
	case EMMOClientResourceType::Mana:
		if (!Attributes) return false;
		Attributes->ApplyAuthoritativeManaCurrent(ValueAfter);
		return true;
	case EMMOClientResourceType::Energy:
	{
		const double RoundedEnergy = FMath::RoundToDouble(Projection.ValueAfter);
		if (!Skills || RoundedEnergy > static_cast<double>(MAX_int32)
			|| !FMath::IsNearlyEqual(Projection.ValueAfter, RoundedEnergy))
		{
			return false;
		}
		const int32 SkillEnergy = static_cast<int32>(RoundedEnergy);
		Skills->ApplyAuthoritativeSkillEnergy(
			SkillEnergy, Projection.OccurredAtMs, Projection.EventSequence);
		if (!Skills->HasAuthoritativeSkillEnergy()) return false;
		// Existing HUD resources expose skill energy through the mana pool.
		if (Attributes)
		{
			Attributes->ApplyAuthoritativeManaCurrent(
				static_cast<float>(
					Skills->GetAuthoritativeRemainingSkillEnergy()));
		}
		return true;
	}
	default:
		return false;
	}
}

void APlayerCharacter::HandleMMOSkillBookChanged()
{
	if (!SkillComponent) return;
	const UMMOCharacterGameplayStateSubsystem* GameplayState = MMOGameplayStateSubsystem.Get();
	if (!GameplayState || !GameplayState->HasSkillBook())
	{
		SkillComponent->ClearAuthoritativeSkillBook();
		SkillComponent->ClearActionBarBindings();
		return;
	}
	const FMMOClientSkillBook SkillBook = GameplayState->GetSkillBook();
	FLocalMMOSkillIdentity LocalIdentity;
	if (!ResolveLocalMMOSkillIdentity(
		GetGameInstance(), MMOStateSubsystem.Get(), LocalIdentity)
		|| SkillBook.CharacterId != LocalIdentity.CharacterId
		|| SkillBook.CasterEntityId != LocalIdentity.EntityId)
	{
		SkillComponent->ClearAuthoritativeSkillBook();
		SkillComponent->ClearActionBarBindings();
		return;
	}
	SkillComponent->ApplyAuthoritativeSkillBook(SkillBook);
	if (MMOCombatStateSubsystem.IsValid())
	{
		for (const FMMOClientLearnedSkill& Learned : SkillBook.LearnedSkills)
		{
			HandleMMORuntimeSkillCooldownChanged(Learned.SkillId);
		}
		HandleMMORuntimeResourceChanged(
			LocalIdentity.EntityId, EMMOClientResourceType::Health);
		HandleMMORuntimeResourceChanged(
			LocalIdentity.EntityId, EMMOClientResourceType::Mana);
		HandleMMORuntimeResourceChanged(
			LocalIdentity.EntityId, EMMOClientResourceType::Energy);
	}

	const UMMOClientBusinessSubsystem* Runtime = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOClientBusinessSubsystem>() : nullptr;
	const FMMOClientSessionContext Session = Runtime
		? Runtime->GetSessionContext() : FMMOClientSessionContext{};
	FMMOActionBarPreferenceKey PreferenceKey;
	PreferenceKey.ServerId = Session.ServerId;
	PreferenceKey.AccountId = Session.AccountId;
	PreferenceKey.CharacterId = Session.CharacterId;
	TArray<FMMOClientActionBarSlot> StoredBindings;
	uint64 StoredCatalogFingerprint = 0;
	const UMMOActionBarPreferenceSubsystem* Preferences = GetGameInstance()
		? GetGameInstance()->GetSubsystem<UMMOActionBarPreferenceSubsystem>() : nullptr;
	if (Preferences && PreferenceKey.IsValid()
		&& PreferenceKey.CharacterId == SkillBook.CharacterId
		&& Preferences->LoadBindings(
			PreferenceKey, StoredBindings, StoredCatalogFingerprint))
	{
		// The stored fingerprint is diagnostic only. Each binding is validated
		// against the current learned book and current executable catalog below.
		(void)StoredCatalogFingerprint;
		SkillComponent->ReplaceActionBarBindings(StoredBindings);
	}
	else
	{
		SkillComponent->ClearActionBarBindings();
	}
}

void APlayerCharacter::HandleMMOQuestJournalChanged()
{
	if (!QuestComponent) return;
	const UMMOClientStateSubsystem* ClientState = MMOStateSubsystem.Get();
	const UMMOCharacterGameplayStateSubsystem* GameplayState = MMOGameplayStateSubsystem.Get();
	if (!ClientState || !ClientState->HasAuthoritativeState()
		|| !GameplayState || !GameplayState->HasQuestJournal())
	{
		QuestComponent->ClearAuthoritativeQuestJournal();
		return;
	}
	const FMMOClientQuestJournal Journal = GameplayState->GetQuestJournal();
	if (Journal.CharacterId != ClientState->GetStateViewRef().Character.CharacterId)
	{
		QuestComponent->ClearAuthoritativeQuestJournal();
		return;
	}
	QuestComponent->ApplyAuthoritativeQuestJournal(Journal);
}

void APlayerCharacter::HandleMMOLocalMovementCorrection(
	const FMMOClientMovementCorrection& Correction)
{
	const UMMOClientStateSubsystem* ClientState = MMOStateSubsystem.Get();
	if (!ClientState || !ClientState->HasAuthoritativeState()
		|| Correction.Snapshot.EntityId
			!= ClientState->GetStateViewRef().Character.EntityId) return;
	const float ActualError = FVector::Distance(GetActorLocation(), Correction.Snapshot.Location);
	if (Correction.bHardCorrection || ActualError >= 500.0f
		|| Correction.Snapshot.MovementMode == EMMOClientMovementMode::Teleporting)
	{
		SetActorLocationAndRotation(Correction.Snapshot.Location,
			Correction.Snapshot.Rotation, false, nullptr, ETeleportType::TeleportPhysics);
		bHasPendingMovementCorrection = false;
		return;
	}
	if (ActualError > 2.0f
		|| FMath::Abs(FMath::FindDeltaAngleDegrees(
			GetActorRotation().Yaw, Correction.Snapshot.Rotation.Yaw)) > 1.0f)
	{
		PendingMovementCorrectionLocation = Correction.Snapshot.Location;
		PendingMovementCorrectionRotation = Correction.Snapshot.Rotation;
		bHasPendingMovementCorrection = true;
	}
}

void APlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bHasPendingMovementCorrection)
	{
		const FVector CorrectedLocation = FMath::VInterpTo(
			GetActorLocation(), PendingMovementCorrectionLocation, DeltaSeconds, 8.0f);
		const FRotator CorrectedRotation = FMath::RInterpTo(
			GetActorRotation(), PendingMovementCorrectionRotation, DeltaSeconds, 10.0f);
		SetActorLocationAndRotation(CorrectedLocation, CorrectedRotation, false);
		if (FVector::DistSquared(CorrectedLocation, PendingMovementCorrectionLocation) <= 1.0f
			&& FMath::Abs(FMath::FindDeltaAngleDegrees(
				CorrectedRotation.Yaw, PendingMovementCorrectionRotation.Yaw)) <= 0.5f)
		{
			bHasPendingMovementCorrection = false;
		}
	}

	if (!AttributeComponent || AttributeComponent->IsDead())
	{
		return;
	}

	if (bSprinting)
	{
		if (!AttributeComponent->SpendStamina(SprintStaminaCostPerSecond * DeltaSeconds))
		{
			StopSprint();
		}
	}
	else
	{
		AttributeComponent->RestoreStamina(StaminaRecoverPerSecond * DeltaSeconds);
	}
	TargetRefreshAccumulator += DeltaSeconds;
	if (TargetRefreshAccumulator >= 0.1f)
	{
		TargetRefreshAccumulator = 0.0f;
		if (UMMOClientTargetingSubsystem* Targeting = MMOTargetingSubsystem.Get())
		{
			Targeting->RefreshCurrentTarget(GetActorLocation());
		}
	}
	SampleAuthoritativeMovement(DeltaSeconds);
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogTemp, Error, TEXT("[RPG] PlayerCharacter requires EnhancedInputComponent"));
		return;
	}

	EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Move);
	EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Look);
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &APlayerCharacter::StartSprint);
	EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &APlayerCharacter::StopSprint);
	EnhancedInput->BindAction(QinggongAction, ETriggerEvent::Started, this, &APlayerCharacter::TryQinggong);
	EnhancedInput->BindAction(BasicAttackAction, ETriggerEvent::Started, this, &APlayerCharacter::BasicAttack);
	EnhancedInput->BindAction(SkillOneAction, ETriggerEvent::Started, this, &APlayerCharacter::CastSkillOne);
	EnhancedInput->BindAction(SkillTwoAction, ETriggerEvent::Started, this, &APlayerCharacter::CastSkillTwo);
	EnhancedInput->BindAction(SkillThreeAction, ETriggerEvent::Started, this, &APlayerCharacter::CastSkillThree);
	EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &APlayerCharacter::Interact);
	EnhancedInput->BindAction(TargetAction, ETriggerEvent::Started, this, &APlayerCharacter::SelectTarget);
	PlayerInputComponent->BindKey(EKeys::Four, IE_Pressed, this, &APlayerCharacter::CastSkillFour);
	PlayerInputComponent->BindKey(EKeys::Five, IE_Pressed, this, &APlayerCharacter::CastSkillFive);
	PlayerInputComponent->BindKey(EKeys::Six, IE_Pressed, this, &APlayerCharacter::CastSkillSix);
	PlayerInputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &APlayerCharacter::CastSkillSeven);
	PlayerInputComponent->BindKey(EKeys::Eight, IE_Pressed, this, &APlayerCharacter::CastSkillEight);
	PlayerInputComponent->BindKey(EKeys::Nine, IE_Pressed, this, &APlayerCharacter::CastSkillNine);
	PlayerInputComponent->BindKey(EKeys::Zero, IE_Pressed, this, &APlayerCharacter::CastSkillZero);
}

void APlayerCharacter::BuildDefaultInputMapping()
{
	if (!DefaultMappingContext)
	{
		return;
	}

	FEnhancedActionKeyMapping& MoveForward = DefaultMappingContext->MapKey(MoveAction, EKeys::W);
	AddSwizzleModifier(DefaultMappingContext, MoveForward);

	FEnhancedActionKeyMapping& MoveBackward = DefaultMappingContext->MapKey(MoveAction, EKeys::S);
	AddNegateModifier(DefaultMappingContext, MoveBackward);
	AddSwizzleModifier(DefaultMappingContext, MoveBackward);

	FEnhancedActionKeyMapping& MoveRight = DefaultMappingContext->MapKey(MoveAction, EKeys::D);
	MoveRight.Modifiers.Reset();

	FEnhancedActionKeyMapping& MoveLeft = DefaultMappingContext->MapKey(MoveAction, EKeys::A);
	AddNegateModifier(DefaultMappingContext, MoveLeft);

	DefaultMappingContext->MapKey(LookAction, EKeys::Mouse2D);
	DefaultMappingContext->MapKey(JumpAction, EKeys::SpaceBar);
	DefaultMappingContext->MapKey(SprintAction, EKeys::LeftShift);
	DefaultMappingContext->MapKey(QinggongAction, EKeys::Q);
	DefaultMappingContext->MapKey(BasicAttackAction, EKeys::LeftMouseButton);
	DefaultMappingContext->MapKey(SkillOneAction, EKeys::One);
	DefaultMappingContext->MapKey(SkillTwoAction, EKeys::Two);
	DefaultMappingContext->MapKey(SkillThreeAction, EKeys::Three);
	DefaultMappingContext->MapKey(InteractAction, EKeys::E);
	DefaultMappingContext->MapKey(TargetAction, EKeys::Tab);
}

void APlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D MovementVector = Value.Get<FVector2D>();
	if (!Controller || MovementVector.IsNearlyZero())
	{
		return;
	}

	const FRotator Rotation = Controller->GetControlRotation();
	const FRotator YawRotation(0.0f, Rotation.Yaw, 0.0f);
	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	AddMovementInput(ForwardDirection, MovementVector.Y);
	AddMovementInput(RightDirection, MovementVector.X);
}

void APlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	AddControllerYawInput(LookAxisVector.X);
	AddControllerPitchInput(-LookAxisVector.Y);
}

void APlayerCharacter::StartSprint()
{
	if (AttributeComponent && AttributeComponent->GetCurrentStamina() > 1.0f)
	{
		bSprinting = true;
		UpdateSprintSpeed();
	}
}

void APlayerCharacter::StopSprint()
{
	bSprinting = false;
	UpdateSprintSpeed();
}

void APlayerCharacter::TryQinggong()
{
	if (!AttributeComponent || !GetWorld())
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now - LastQinggongTime < QinggongCooldown)
	{
		return;
	}

	if (!AttributeComponent->SpendStamina(QinggongStaminaCost))
	{
		return;
	}

	LastQinggongTime = Now;
	const FVector LaunchVelocity = GetActorForwardVector() * 1200.0f + FVector(0.0f, 0.0f, 260.0f);
	LaunchCharacter(LaunchVelocity, true, true);
	UE_LOG(LogTemp, Log, TEXT("[RPG] Qinggong placeholder triggered"));
}

void APlayerCharacter::BasicAttack()
{
	if (CombatComponent)
	{
		CombatComponent->BasicAttack();
	}
}

void APlayerCharacter::CastSkillOne()
{
	CastSkillSlot(0);
}

void APlayerCharacter::CastSkillTwo()
{
	CastSkillSlot(1);
}

void APlayerCharacter::CastSkillThree()
{
	CastSkillSlot(2);
}

void APlayerCharacter::CastSkillFour() { CastSkillSlot(3); }
void APlayerCharacter::CastSkillFive() { CastSkillSlot(4); }
void APlayerCharacter::CastSkillSix() { CastSkillSlot(5); }
void APlayerCharacter::CastSkillSeven() { CastSkillSlot(6); }
void APlayerCharacter::CastSkillEight() { CastSkillSlot(7); }
void APlayerCharacter::CastSkillNine() { CastSkillSlot(8); }
void APlayerCharacter::CastSkillZero() { CastSkillSlot(9); }

bool APlayerCharacter::CastSkillSlot(const int32 SlotIndex)
{
	if (!SkillComponent)
	{
		return false;
	}
	const UGameInstance* GameInstance = GetGameInstance();
	const UConfigManager* ConfigManager = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	const UMMOClientBusinessSubsystem* Runtime = GameInstance
		? GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>() : nullptr;
	const bool bOnlineMode = Runtime
		&& Runtime->GetSessionContext().Mode == EMMOClientRuntimeMode::Online;
	FString SkillCode;
	FMMOClientActionBarSlot BoundSlot;
	if (SkillComponent->GetActionBarSlot(SlotIndex, BoundSlot) && ConfigManager)
	{
		if (const FYijianSkillDefinition* BoundSkill =
			ConfigManager->GetYijianSkillConfigByNumericId(BoundSlot.SkillId))
		{
			SkillCode = BoundSkill->SkillId;
		}
	}
	if (!bOnlineMode && SkillCode.IsEmpty() && KnownSkillIds.IsValidIndex(SlotIndex))
	{
		SkillCode = KnownSkillIds[SlotIndex];
	}
	const FYijianSkillDefinition* Skill = ConfigManager
		? ConfigManager->GetYijianSkillConfig(SkillCode) : nullptr;
	if (!Skill || Skill->IsPassive())
	{
		return false;
	}
	if (bOnlineMode)
	{
		const UMMONetworkSubsystem* Network = MMONetworkSubsystem.Get();
		if (!Network || !Network->IsConnected() || !Network->IsWorldSessionReady()
			|| !Network->IsRuntimeStreamAvailable())
		{
			return false;
		}
		FMMOClientTargetSpec Target;
		if (!BuildMMOSkillTarget(*Skill, Target))
		{
			UE_LOG(LogTemp, Verbose, TEXT("[MMO] Skill %s has no valid selected target."),
				*Skill->SkillId);
			return false;
		}
		FString Error;
		if (!SkillComponent->RequestAuthoritativeSkillCast(
			Skill->NumericSkillId, Target, Error))
		{
			UE_LOG(LogTemp, Verbose, TEXT("[MMO] Skill intent rejected locally: %s"), *Error);
			return false;
		}
		return true;
	}

	return SkillComponent->TryCastSkill(SkillCode);
}

bool APlayerCharacter::BuildMMOSkillTarget(
	const FYijianSkillDefinition& Skill, FMMOClientTargetSpec& OutTarget) const
{
	OutTarget = FMMOClientTargetSpec{};
	if (Skill.TargetMode.Equals(TEXT("Self"), ESearchCase::IgnoreCase)
		|| Skill.TargetMode.Equals(TEXT("AreaAroundSelf"), ESearchCase::IgnoreCase))
	{
		OutTarget.Kind = EMMOClientTargetKind::Self;
		OutTarget.Location = GetActorLocation();
		return true;
	}
	const bool bFriendlyTarget = Skill.TargetRelation.Equals(
		TEXT("Friendly"), ESearchCase::IgnoreCase)
		|| Skill.TargetRelation.Equals(TEXT("NonHostile"), ESearchCase::IgnoreCase)
		|| Skill.TargetRelation.Equals(TEXT("Party"), ESearchCase::IgnoreCase);
	if (bFriendlyTarget && (Skill.TargetMode.Equals(TEXT("SingleEntity"), ESearchCase::IgnoreCase)
		|| Skill.TargetMode.Equals(TEXT("AreaAroundTarget"), ESearchCase::IgnoreCase)))
	{
		if (const UMMOClientTargetingSubsystem* Targeting = MMOTargetingSubsystem.Get();
			Targeting && Targeting->HasCurrentTarget())
		{
			const FMMOClientTargetSelection Selection = Targeting->GetCurrentTarget();
			if (Selection.Entity.Kind == EMMOClientEntityKind::Player
				&& Selection.Disposition != EMMOClientTargetDisposition::Hostile)
			{
				OutTarget.Kind = EMMOClientTargetKind::Entity;
				OutTarget.Entity = Selection.Entity;
				OutTarget.Location = Selection.LastKnownLocation;
				return true;
			}
		}
		FLocalMMOSkillIdentity LocalIdentity;
		if (!ResolveLocalMMOSkillIdentity(
			GetGameInstance(), MMOStateSubsystem.Get(), LocalIdentity))
		{
			return false;
		}
		OutTarget.Kind = EMMOClientTargetKind::Entity;
		OutTarget.Entity.EntityId = LocalIdentity.EntityId;
		OutTarget.Entity.Kind = EMMOClientEntityKind::Player;
		OutTarget.Location = GetActorLocation();
		return true;
	}
	if (Skill.TargetMode.Equals(TEXT("Direction"), ESearchCase::IgnoreCase))
	{
		OutTarget.Kind = EMMOClientTargetKind::Direction;
		OutTarget.Location = GetActorLocation();
		OutTarget.Direction = GetActorForwardVector();
		return true;
	}
	if (Skill.TargetMode.Equals(TEXT("GroundPoint"), ESearchCase::IgnoreCase))
	{
		OutTarget.Kind = EMMOClientTargetKind::GroundPoint;
		if (const UMMOClientTargetingSubsystem* Targeting = MMOTargetingSubsystem.Get();
			Targeting && Targeting->HasCurrentTarget())
		{
			OutTarget.Location = Targeting->GetCurrentTarget().LastKnownLocation;
		}
		else
		{
			const UGameInstance* GameInstance = GetGameInstance();
			const UConfigManager* ConfigManager = GameInstance
				? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
			if (!ConfigManager || !ConfigManager->IsYijianRangeUnitScaleConfirmed())
			{
				return false;
			}
			const FYijianSkillLevelConfig* Level = Skill.GetReferenceLevelDefinition();
			const float RangeCm = Level
				? static_cast<float>(Level->RangeUnits
					* ConfigManager->GetYijianRangeUnitCentimeters()) : 0.0f;
			OutTarget.Location = GetActorLocation() + GetActorForwardVector() * RangeCm;
		}
		return true;
	}
	if (Skill.TargetMode.Equals(TEXT("None"), ESearchCase::IgnoreCase))
	{
		OutTarget.Kind = EMMOClientTargetKind::None;
		return true;
	}
	const UMMOClientTargetingSubsystem* Targeting = MMOTargetingSubsystem.Get();
	return Targeting && Targeting->BuildCurrentEntityTargetSpec(OutTarget);
}

void APlayerCharacter::InitializeDefaultSkillActionBar()
{
	if (!SkillComponent) return;
	const UGameInstance* GameInstance = GetGameInstance();
	const UConfigManager* ConfigManager = GameInstance
		? GameInstance->GetSubsystem<UConfigManager>() : nullptr;
	if (!ConfigManager) return;
	const UMMOClientBusinessSubsystem* Runtime = GameInstance
		? GameInstance->GetSubsystem<UMMOClientBusinessSubsystem>() : nullptr;
	if (Runtime && Runtime->GetSessionContext().Mode == EMMOClientRuntimeMode::Online)
	{
		return;
	}
	for (int32 SlotIndex = 0; SlotIndex < KnownSkillIds.Num()
		&& SlotIndex < USkillComponent::ActionBarSlotCount; ++SlotIndex)
	{
		FMMOClientActionBarSlot Existing;
		if (SkillComponent->GetActionBarSlot(SlotIndex, Existing)) continue;
		if (const FYijianSkillDefinition* Skill =
			ConfigManager->GetYijianSkillConfig(KnownSkillIds[SlotIndex]); Skill && !Skill->IsPassive())
		{
			SkillComponent->BindSkillToActionBar(SlotIndex, Skill->NumericSkillId);
		}
	}
}

void APlayerCharacter::HandleMMOSkillCastRequested(const FMMOClientSkillCastIntent& Intent)
{
	UMMONetworkSubsystem* Network = MMONetworkSubsystem.Get();
	if (!Network || Network->RequestSkillCast(Intent.SkillId, Intent.Target) == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Failed to send skill cast: %s"),
			Network ? *Network->GetLastError() : TEXT("network_unavailable"));
	}
}

void APlayerCharacter::HandleMMOSkillCastResult(
	const mmo::skill_wire::SkillCastWireResult& Result)
{
	if (!SkillComponent || !Result.skill_id.isValid()) return;
	if (Result.request_id.value > static_cast<uint64>(MAX_int64)
		|| Result.cast_id.value > static_cast<uint64>(MAX_int64)
		|| Result.caster_entity_id.value > static_cast<uint64>(MAX_int64))
	{
		UE_LOG(LogTemp, Error, TEXT("[MMO] Skill result ids exceed the client domain."));
		return;
	}
	FLocalMMOSkillIdentity LocalIdentity;
	const bool bHasLocalIdentity = ResolveLocalMMOSkillIdentity(
		GetGameInstance(), MMOStateSubsystem.Get(), LocalIdentity);
	if (Result.caster_entity_id.isValid()
		&& (!bHasLocalIdentity
			|| static_cast<int64>(Result.caster_entity_id.value) != LocalIdentity.EntityId))
	{
		UE_LOG(LogTemp, Error, TEXT("[MMO] Skill result caster does not match the local character."));
		return;
	}
	if (Result.synthetic_failure)
	{
		const FMMOClientSkillCastState CurrentCast =
			SkillComponent->GetAuthoritativeSkillCastState();
		if (CurrentCast.RequestId == static_cast<int64>(Result.request_id.value))
		{
			SkillComponent->ClearAuthoritativeSkillCastState();
		}
		return;
	}
	SkillComponent->ApplyAuthoritativeCooldownResult(
		Result.skill_id.value, Result.skill_ready_at_ms, Result.global_ready_at_ms,
		Result.server_timestamp_ms,
		Result.caster_entity_id.isValid() ? Result.remaining_skill_energy : -1);
	if (AttributeComponent && Result.caster_entity_id.isValid()
		&& SkillComponent->HasAuthoritativeSkillEnergy())
	{
		AttributeComponent->ApplyAuthoritativeManaCurrent(
			static_cast<float>(
				SkillComponent->GetAuthoritativeRemainingSkillEnergy()));
	}
	if (Result.phase == mmo::SkillCastPhase::Rejected)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[MMO] Skill %u was rejected by the authoritative server (reason %u)."),
			Result.skill_id.value, static_cast<uint8>(Result.failure_reason));
		return;
	}

	FMMOClientSkillCastState CastState;
	CastState.CastId = static_cast<int64>(Result.cast_id.value);
	CastState.RequestId = static_cast<int64>(Result.request_id.value);
	CastState.Caster.EntityId = static_cast<int64>(Result.caster_entity_id.value);
	CastState.Caster.Kind = EMMOClientEntityKind::Player;
	CastState.SkillId = Result.skill_id.value;
	CastState.SkillLevel = Result.skill_level;
	if (!ToClientSkillTarget(Result.original_target, CastState.Target))
	{
		UE_LOG(LogTemp, Error, TEXT("[MMO] Skill result target context is invalid."));
		return;
	}
	CastState.Phase = static_cast<EMMOClientSkillCastPhase>(Result.phase);
	CastState.EndReason = static_cast<EMMOClientSkillCastFailureReason>(Result.failure_reason);
	CastState.StartedAtMs = Result.started_at_ms;
	CastState.CompletesAtMs = Result.completes_at_ms;
	CastState.OccurredAtMs = Result.server_timestamp_ms;
	SkillComponent->ApplyAuthoritativeSkillCastState(CastState);
}

void APlayerCharacter::HandleMMORuntimeRecoveryApplied(
	const FMMOClientRuntimeRecoveryApplied& Applied)
{
	FLocalMMOSkillIdentity LocalIdentity;
	if (!SkillComponent || Applied.LastEventSequence < 0
		|| Applied.ServerTimestampMs < 0 || Applied.RemainingSkillEnergy < 0
		|| !ResolveLocalMMOSkillIdentity(
			GetGameInstance(), MMOStateSubsystem.Get(), LocalIdentity))
	{
		return;
	}
	SkillComponent->ApplyAuthoritativeSkillEnergy(
		Applied.RemainingSkillEnergy,
		Applied.ServerTimestampMs,
		Applied.LastEventSequence);
	if (AttributeComponent && SkillComponent->HasAuthoritativeSkillEnergy())
	{
		AttributeComponent->ApplyAuthoritativeManaCurrent(
			static_cast<float>(
				SkillComponent->GetAuthoritativeRemainingSkillEnergy()));
	}
}

void APlayerCharacter::HandleMMONetworkStateChanged(
	const EMMONetworkState OldState, const EMMONetworkState NewState)
{
	(void)OldState;
	if (NewState == EMMONetworkState::Connected || !SkillComponent) return;
	SkillComponent->ClearAuthoritativeSkillBook();
	SkillComponent->ClearAuthoritativeSkillCastState();
}

void APlayerCharacter::Interact()
{
	if (!FollowCamera || !GetWorld())
	{
		return;
	}
	if (const UMMOClientStateSubsystem* ClientState = MMOStateSubsystem.Get();
		ClientState && ClientState->HasAuthoritativeState())
	{
		UGameInstance* GameInstance = GetGameInstance();
		const UMMOWorldInteractionStateSubsystem* WorldState = GameInstance
			? GameInstance->GetSubsystem<UMMOWorldInteractionStateSubsystem>() : nullptr;
		UMMOClientIntentSubsystem* Intents = GameInstance
			? GameInstance->GetSubsystem<UMMOClientIntentSubsystem>() : nullptr;
		FMMOClientNpcInstance Npc;
		FString Error;
		if (WorldState && Intents
			&& WorldState->FindClosestInteractableNpc(GetActorLocation(), 300.0f, Npc)
			&& Intents->RequestNpcInteraction(Npc.EntityId, Error))
		{
			return;
		}
		UE_LOG(LogTemp, Verbose, TEXT("[MMO] No validated authoritative NPC interaction: %s"),
			Error.IsEmpty() ? TEXT("npc_not_in_range") : *Error);
		return;
	}

	const FVector Start = FollowCamera->GetComponentLocation();
	const FVector End = Start + FollowCamera->GetForwardVector() * 650.0f;
	FHitResult Hit;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(RPGInteractTrace), false, this);

	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams))
	{
		if (ANPCCharacter* NPC = Cast<ANPCCharacter>(Hit.GetActor()))
		{
			NPC->Interact(this);
			return;
		}
	}

	TArray<FOverlapResult> Overlaps;
	FCollisionObjectQueryParams ObjectQueryParams(ECC_Pawn);
	if (GetWorld()->OverlapMultiByObjectType(Overlaps, GetActorLocation(), FQuat::Identity, ObjectQueryParams, FCollisionShape::MakeSphere(300.0f), QueryParams))
	{
		for (const FOverlapResult& Result : Overlaps)
		{
			if (ANPCCharacter* NPC = Cast<ANPCCharacter>(Result.GetActor()))
			{
				NPC->Interact(this);
				return;
			}
		}
	}

	UE_LOG(LogTemp, Verbose, TEXT("[RPG] Interact found no NPC"));
}

void APlayerCharacter::SelectTarget()
{
	if (!FollowCamera) return;
	UMMOClientTargetingSubsystem* Targeting = MMOTargetingSubsystem.Get();
	if (!Targeting) return;
	FString Error;
	if (!Targeting->SelectBestMonster(FollowCamera->GetComponentLocation(),
		FollowCamera->GetForwardVector(), 3000.0f, 0.35f, Error))
	{
		Targeting->ClearCurrentTarget();
		UE_LOG(LogTemp, Verbose, TEXT("[MMO] Target selection failed: %s"), *Error);
	}
}

void APlayerCharacter::SampleAuthoritativeMovement(const float DeltaSeconds)
{
	const UMMOClientStateSubsystem* ClientState = MMOStateSubsystem.Get();
	UMMOClientMovementStateSubsystem* MovementState = MMOMovementStateSubsystem.Get();
	if (!ClientState || !ClientState->HasAuthoritativeState() || !MovementState) return;
	MovementSampleAccumulator += DeltaSeconds;
	if (MovementSampleAccumulator < 0.1f) return;
	MovementSampleAccumulator = FMath::Fmod(MovementSampleAccumulator, 0.1f);

	const UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement) return;
	FMMOClientMovementInputSample Sample;
	Sample.EntityId = ClientState->GetStateViewRef().Character.EntityId;
	Sample.ClientSequence = NextMovementInputSequence++;
	Sample.ClientTimestampMs = PlayerUtcNowMs();
	Sample.Location = GetActorLocation();
	Sample.Rotation = GetActorRotation();
	Sample.Velocity = GetVelocity();
	Sample.InputDirection = GetLastMovementInputVector().GetClampedToMaxSize(1.0);
	Sample.bSprintRequested = bSprinting;
	if (Movement->IsFalling()) Sample.MovementMode = EMMOClientMovementMode::Falling;
	else if (Movement->IsSwimming()) Sample.MovementMode = EMMOClientMovementMode::Swimming;
	else if (Movement->MovementMode == MOVE_Flying) Sample.MovementMode = EMMOClientMovementMode::Flying;
	else Sample.MovementMode = EMMOClientMovementMode::Grounded;
	FString Error;
	if (!MovementState->RecordLocalInput(Sample, Error))
	{
		UE_LOG(LogTemp, Verbose, TEXT("[MMO] Movement sample rejected: %s"), *Error);
	}
}

void APlayerCharacter::UpdateSprintSpeed()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement || !AttributeComponent)
	{
		return;
	}

	Movement->MaxWalkSpeed = AttributeComponent->GetMoveSpeedValue() * (bSprinting ? SprintMultiplier : 1.0f);
}
