#include "Character/BaseCharacter.h"

#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Skill/SkillComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ABaseCharacter::ABaseCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	AttributeComponent = CreateDefaultSubobject<UAttributeComponent>(TEXT("AttributeComponent"));
	CombatComponent = CreateDefaultSubobject<UCombatComponent>(TEXT("CombatComponent"));
	SkillComponent = CreateDefaultSubobject<USkillComponent>(TEXT("SkillComponent"));
	PlaceholderMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderMesh"));
	PlaceholderMeshComponent->SetupAttachment(RootComponent);
	PlaceholderMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderMeshComponent->SetRelativeScale3D(FVector(0.45f, 0.45f, 1.8f));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaceholderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (PlaceholderMesh.Succeeded())
	{
		PlaceholderMeshComponent->SetStaticMesh(PlaceholderMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> TutorialCharacterMesh(TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP"));
	if (TutorialCharacterMesh.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(TutorialCharacterMesh.Object);
		GetMesh()->SetRelativeLocation(FVector(0.0f, 0.0f, -92.0f));
		GetMesh()->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
		PlaceholderMeshComponent->SetHiddenInGame(true);
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> TutorialAnim(TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP_AnimBlueprint"));
	if (TutorialAnim.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(TutorialAnim.Class);
	}
}

void ABaseCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (AttributeComponent)
	{
		AttributeComponent->OnDeath.AddDynamic(this, &ABaseCharacter::OnCharacterDeath);
	}
}

FString ABaseCharacter::GetTargetConfigId_Implementation() const
{
	return CharacterConfigId;
}

ECombatFaction ABaseCharacter::GetCombatFaction_Implementation() const
{
	return CombatFaction;
}

void ABaseCharacter::HandleKilledBy_Implementation(AActor* Killer)
{
	UE_LOG(LogTemp, Verbose, TEXT("[RPG] %s killed by %s"), *GetNameSafe(this), *GetNameSafe(Killer));
}

void ABaseCharacter::HandleDeath()
{
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->DisableMovement();
	}

	UE_LOG(LogTemp, Log, TEXT("[RPG] %s died"), *GetNameSafe(this));
}

void ABaseCharacter::OnCharacterDeath()
{
	HandleDeath();
}
