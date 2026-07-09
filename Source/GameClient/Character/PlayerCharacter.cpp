#include "Character/PlayerCharacter.h"

#include "Attributes/AttributeComponent.h"
#include "Camera/CameraComponent.h"
#include "Combat/CombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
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
#include "NPC/NPCCharacter.h"
#include "Quest/QuestComponent.h"
#include "Skill/SkillComponent.h"

namespace
{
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
}

void APlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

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

void APlayerCharacter::UpdateSprintSpeed()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!Movement || !AttributeComponent)
	{
		return;
	}

	Movement->MaxWalkSpeed = AttributeComponent->GetMoveSpeedValue() * (bSprinting ? SprintMultiplier : 1.0f);
}
