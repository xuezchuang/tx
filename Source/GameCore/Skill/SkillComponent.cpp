#include "Skill/SkillComponent.h"

#include "Attributes/AttributeComponent.h"
#include "Combat/CombatComponent.h"
#include "Config/ConfigManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

USkillComponent::USkillComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool USkillComponent::TryCastSkill(const FString& SkillId)
{
	UWorld* World = GetWorld();
	if (!World || SkillId.IsEmpty())
	{
		return false;
	}

	UConfigManager* ConfigManager = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const FSkillConfigRow* SkillConfig = ConfigManager ? ConfigManager->GetSkillConfig(SkillId) : nullptr;
	if (!SkillConfig)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RPG] Skill config not found: %s"), *SkillId);
		return false;
	}

	const float Now = World->GetTimeSeconds();
	const float* EndTime = CooldownEndTimes.Find(SkillId);
	if (EndTime && *EndTime > Now)
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Skill %s cooldown remaining %.2f"), *SkillId, *EndTime - Now);
		return false;
	}

	AActor* OwnerActor = GetOwner();
	UAttributeComponent* Attributes = OwnerActor ? OwnerActor->FindComponentByClass<UAttributeComponent>() : nullptr;
	UCombatComponent* Combat = OwnerActor ? OwnerActor->FindComponentByClass<UCombatComponent>() : nullptr;
	if (!Attributes || !Combat || Attributes->IsDead())
	{
		return false;
	}

	if (Attributes->GetCurrentMana() < SkillConfig->ManaCost || Attributes->GetCurrentStamina() < SkillConfig->StaminaCost)
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Not enough resource for skill %s"), *SkillId);
		return false;
	}

	const bool bExecuted = Combat->ExecuteSkill(*SkillConfig);
	if (!bExecuted)
	{
		return false;
	}

	Attributes->SpendMana(SkillConfig->ManaCost);
	Attributes->SpendStamina(SkillConfig->StaminaCost);
	CooldownEndTimes.Add(SkillId, Now + SkillConfig->Cooldown);

	UE_LOG(LogTemp, Log, TEXT("[RPG] %s cast skill %s"), *GetNameSafe(OwnerActor), *SkillId);
	return true;
}

float USkillComponent::GetCooldownRemaining(const FString& SkillId) const
{
	const UWorld* World = GetWorld();
	const float* EndTime = CooldownEndTimes.Find(SkillId);
	if (!World || !EndTime)
	{
		return 0.0f;
	}

	return FMath::Max(0.0f, *EndTime - World->GetTimeSeconds());
}
