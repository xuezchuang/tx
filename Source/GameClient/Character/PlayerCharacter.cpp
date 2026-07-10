#include "Character/PlayerCharacter.h"

#include "Attributes/AttributeComponent.h"
#include "Camera/CameraComponent.h"
#include "Combat/CombatComponent.h"
#include "Components/CapsuleComponent.h"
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
#include "MMO/MMOClientMovementStateSubsystem.h"
#include "MMO/MMOCharacterGameplayStateSubsystem.h"
#include "MMO/MMOCombatStateSubsystem.h"
#include "MMO/MMOClientStateSubsystem.h"
#include "MMO/MMOClientTargetingSubsystem.h"
#include "MMO/MMOWorldInteractionStateSubsystem.h"
#include "Misc/DateTime.h"
#include "NPC/NPCCharacter.h"
#include "Quest/QuestComponent.h"
#include "Skill/SkillComponent.h"

namespace
{
int64 UtcNowMs()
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
}

void APlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMMOClientStateSubsystem* State = MMOStateSubsystem.Get())
	{
		State->OnStateChanged.RemoveDynamic(this, &APlayerCharacter::HandleMMOClientStateChanged);
	}
	if (UMMOCombatStateSubsystem* CombatState = MMOCombatStateSubsystem.Get())
	{
		CombatState->OnSkillCastsChanged.RemoveDynamic(this, &APlayerCharacter::HandleMMOSkillCastsChanged);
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
			SkillComponent->ClearAuthoritativeSkillBook();
			SkillComponent->ClearAuthoritativeSkillCastState();
		}
		if (QuestComponent) QuestComponent->ClearAuthoritativeQuestJournal();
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
	const UMMOClientStateSubsystem* State = MMOStateSubsystem.Get();
	const UMMOCombatStateSubsystem* CombatState = MMOCombatStateSubsystem.Get();
	if (!State || !State->HasAuthoritativeState() || !CombatState)
	{
		SkillComponent->ClearAuthoritativeSkillCastState();
		return;
	}
	const int64 LocalEntityId = State->GetStateViewRef().Character.EntityId;
	if (CasterEntityId != 0 && CasterEntityId != LocalEntityId) return;
	FMMOClientSkillCastState Cast;
	if (CombatState->FindLatestSkillCastForCaster(LocalEntityId, Cast))
	{
		SkillComponent->ApplyAuthoritativeSkillCastState(Cast);
	}
	else
	{
		SkillComponent->ClearAuthoritativeSkillCastState();
	}
}

void APlayerCharacter::HandleMMOSkillBookChanged()
{
	if (!SkillComponent) return;
	const UMMOClientStateSubsystem* ClientState = MMOStateSubsystem.Get();
	const UMMOCharacterGameplayStateSubsystem* GameplayState = MMOGameplayStateSubsystem.Get();
	if (!ClientState || !ClientState->HasAuthoritativeState()
		|| !GameplayState || !GameplayState->HasSkillBook())
	{
		SkillComponent->ClearAuthoritativeSkillBook();
		return;
	}
	const FMMOClientSkillBook SkillBook = GameplayState->GetSkillBook();
	if (SkillBook.CharacterId != ClientState->GetStateViewRef().Character.CharacterId)
	{
		SkillComponent->ClearAuthoritativeSkillBook();
		return;
	}
	SkillComponent->ApplyAuthoritativeSkillBook(SkillBook);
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
	if (SkillComponent && KnownSkillIds.IsValidIndex(0))
	{
		SkillComponent->TryCastSkill(KnownSkillIds[0]);
	}
}

void APlayerCharacter::CastSkillTwo()
{
	if (SkillComponent && KnownSkillIds.IsValidIndex(1))
	{
		SkillComponent->TryCastSkill(KnownSkillIds[1]);
	}
}

void APlayerCharacter::CastSkillThree()
{
	if (SkillComponent && KnownSkillIds.IsValidIndex(2))
	{
		SkillComponent->TryCastSkill(KnownSkillIds[2]);
	}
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
	Sample.ClientTimestampMs = UtcNowMs();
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
