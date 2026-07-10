#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MMO/Client/MMOClientTypes.h"
#include "RPGTypes.h"
#include "EquipmentComponent.generated.h"

class UInventoryComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnEquipmentChangedSignature);

UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class GAMECORE_API UEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEquipmentComponent();

	UPROPERTY(BlueprintAssignable, Category = "RPG|Equipment")
	FOnEquipmentChangedSignature OnEquipmentChanged;

	UFUNCTION(BlueprintCallable, Category = "RPG|Equipment")
	bool EquipItem(const FString& ItemId, UInventoryComponent* Inventory);

	UFUNCTION(BlueprintCallable, Category = "RPG|Equipment")
	bool UnequipSlot(EEquipmentSlot Slot, UInventoryComponent* Inventory);

	UFUNCTION(BlueprintPure, Category = "RPG|Equipment")
	FString GetEquippedItemId(EEquipmentSlot Slot) const;

	void ApplyAuthoritativeEquipment(const TArray<FMMOClientEquippedItem>& NewEquipment,
		const TArray<FMMOClientItemInstance>& ItemInstances);

	void ClearAuthoritativeEquipment();

	UFUNCTION(BlueprintPure, Category = "MMO|Equipment")
	bool IsAuthoritativeEquipmentActive() const { return bAuthoritativeEquipmentActive; }

	UFUNCTION(BlueprintPure, Category = "MMO|Equipment")
	TArray<FMMOClientEquippedItem> GetAuthoritativeEquipment() const { return AuthoritativeEquipment; }

	const TMap<EEquipmentSlot, FString>& GetEquippedItems() const { return EquippedItems; }
	void SetEquippedItems(const TMap<EEquipmentSlot, FString>& NewEquippedItems);

private:
	UPROPERTY(VisibleAnywhere, Category = "RPG|Equipment")
	TMap<EEquipmentSlot, FString> EquippedItems;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Equipment")
	TArray<FMMOClientEquippedItem> AuthoritativeEquipment;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Equipment")
	TArray<FMMOClientItemInstance> AuthoritativeItemInstances;

	UPROPERTY(VisibleAnywhere, Category = "MMO|Equipment")
	bool bAuthoritativeEquipmentActive = false;

	void ApplyEquipmentBonuses();
	void ApplyAuthoritativeEquipmentBonuses();
};
