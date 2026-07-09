#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RPGTypes.h"
#include "InventoryComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChangedSignature);

UCLASS(ClassGroup = (RPG), meta = (BlueprintSpawnableComponent))
class GAMECORE_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	UPROPERTY(BlueprintAssignable, Category = "RPG|Inventory")
	FOnInventoryChangedSignature OnInventoryChanged;

	UFUNCTION(BlueprintCallable, Category = "RPG|Inventory")
	bool AddItem(const FString& ItemId, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "RPG|Inventory")
	bool RemoveItem(const FString& ItemId, int32 Count);

	UFUNCTION(BlueprintCallable, Category = "RPG|Inventory")
	bool UseItem(const FString& ItemId);

	UFUNCTION(BlueprintPure, Category = "RPG|Inventory")
	int32 GetItemCount(const FString& ItemId) const;

	const TArray<FInventoryItemStack>& GetItems() const { return Items; }
	void SetItems(const TArray<FInventoryItemStack>& NewItems);

private:
	UPROPERTY(VisibleAnywhere, Category = "RPG|Inventory")
	TArray<FInventoryItemStack> Items;

	int32 FindItemIndex(const FString& ItemId) const;
	int32 GetMaxStack(const FString& ItemId) const;
};
