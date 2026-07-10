#include "Inventory/InventoryComponent.h"

#include "Attributes/AttributeComponent.h"
#include "Config/ConfigManager.h"
#include "Equipment/EquipmentComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UInventoryComponent::AddItem(const FString& ItemId, int32 Count)
{
	if (bAuthoritativeInventoryActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Rejected local AddItem while authoritative inventory is active."));
		return false;
	}
	if (ItemId.IsEmpty() || Count <= 0)
	{
		return false;
	}

	int32 Remaining = Count;
	const int32 MaxStack = GetMaxStack(ItemId);
	for (FInventoryItemStack& Stack : Items)
	{
		if (Stack.ItemId == ItemId && Stack.Count < MaxStack)
		{
			const int32 CanAdd = FMath::Min(Remaining, MaxStack - Stack.Count);
			Stack.Count += CanAdd;
			Remaining -= CanAdd;
			if (Remaining <= 0)
			{
				break;
			}
		}
	}

	while (Remaining > 0)
	{
		FInventoryItemStack NewStack;
		NewStack.ItemId = ItemId;
		NewStack.Count = FMath::Min(Remaining, MaxStack);
		Items.Add(NewStack);
		Remaining -= NewStack.Count;
	}

	OnInventoryChanged.Broadcast();
	UE_LOG(LogTemp, Log, TEXT("[RPG] Added item %s x%d to %s"), *ItemId, Count, *GetNameSafe(GetOwner()));
	return true;
}

bool UInventoryComponent::RemoveItem(const FString& ItemId, int32 Count)
{
	if (bAuthoritativeInventoryActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] Rejected local RemoveItem while authoritative inventory is active."));
		return false;
	}
	if (ItemId.IsEmpty() || Count <= 0 || GetItemCount(ItemId) < Count)
	{
		return false;
	}

	int32 Remaining = Count;
	for (int32 Index = Items.Num() - 1; Index >= 0 && Remaining > 0; --Index)
	{
		FInventoryItemStack& Stack = Items[Index];
		if (Stack.ItemId != ItemId)
		{
			continue;
		}

		const int32 Removed = FMath::Min(Stack.Count, Remaining);
		Stack.Count -= Removed;
		Remaining -= Removed;
		if (Stack.Count <= 0)
		{
			Items.RemoveAt(Index);
		}
	}

	OnInventoryChanged.Broadcast();
	UE_LOG(LogTemp, Log, TEXT("[RPG] Removed item %s x%d from %s"), *ItemId, Count, *GetNameSafe(GetOwner()));
	return true;
}

bool UInventoryComponent::UseItem(const FString& ItemId)
{
	if (bAuthoritativeInventoryActive)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MMO] UseItem must be sent as a server command while authoritative inventory is active."));
		return false;
	}
	if (GetItemCount(ItemId) <= 0)
	{
		return false;
	}

	UWorld* World = GetWorld();
	UConfigManager* ConfigManager = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const FItemConfigRow* ItemConfig = ConfigManager ? ConfigManager->GetItemConfig(ItemId) : nullptr;
	if (!ItemConfig)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RPG] Item config not found: %s"), *ItemId);
		return false;
	}

	if (ItemConfig->ItemType == EItemType::Equipment)
	{
		UEquipmentComponent* Equipment = GetOwner() ? GetOwner()->FindComponentByClass<UEquipmentComponent>() : nullptr;
		return Equipment ? Equipment->EquipItem(ItemId, this) : false;
	}

	if (ItemConfig->ItemType != EItemType::Consumable)
	{
		UE_LOG(LogTemp, Log, TEXT("[RPG] Item %s is not usable yet"), *ItemId);
		return false;
	}

	UAttributeComponent* Attributes = GetOwner() ? GetOwner()->FindComponentByClass<UAttributeComponent>() : nullptr;
	if (!Attributes)
	{
		return false;
	}

	if (!RemoveItem(ItemId, 1))
	{
		return false;
	}

	Attributes->RestoreHealth(ItemConfig->HealAmount);
	Attributes->RestoreMana(ItemConfig->ManaAmount);
	return true;
}

int32 UInventoryComponent::GetItemCount(const FString& ItemId) const
{
	int32 Count = 0;
	for (const FInventoryItemStack& Stack : Items)
	{
		if (Stack.ItemId == ItemId)
		{
			Count += Stack.Count;
		}
	}
	return Count;
}

void UInventoryComponent::SetItems(const TArray<FInventoryItemStack>& NewItems)
{
	bAuthoritativeInventoryActive = false;
	AuthoritativeContainers.Reset();
	Items = NewItems;
	Items.RemoveAll([](const FInventoryItemStack& Stack)
	{
		return Stack.ItemId.IsEmpty() || Stack.Count <= 0;
	});
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::ApplyAuthoritativeInventory(
	const TArray<FMMOClientInventoryContainer>& NewContainers)
{
	AuthoritativeContainers = NewContainers;
	bAuthoritativeInventoryActive = true;

	// Compatibility projection for existing single-player widgets and queries.
	// Exact MMO placement remains available in AuthoritativeContainers.
	TMap<int64, int32> CountsByDefinition;
	for (const FMMOClientInventoryContainer& Container : AuthoritativeContainers)
	{
		if (Container.Kind == EMMOClientInventoryContainerKind::CharacterBank)
		{
			continue;
		}
		for (const FMMOClientInventorySlot& Slot : Container.Slots)
		{
			CountsByDefinition.FindOrAdd(Slot.ItemDefinitionId) += FMath::Max(0, Slot.Quantity);
		}
	}

	Items.Reset(CountsByDefinition.Num());
	for (const TPair<int64, int32>& Pair : CountsByDefinition)
	{
		FInventoryItemStack Stack;
		Stack.ItemId = FString::Printf(TEXT("%lld"), Pair.Key);
		Stack.Count = Pair.Value;
		Items.Add(MoveTemp(Stack));
	}
	OnInventoryChanged.Broadcast();
}

void UInventoryComponent::ClearAuthoritativeInventory()
{
	if (!bAuthoritativeInventoryActive && AuthoritativeContainers.IsEmpty()) return;
	bAuthoritativeInventoryActive = false;
	AuthoritativeContainers.Reset();
	Items.Reset();
	OnInventoryChanged.Broadcast();
}

int32 UInventoryComponent::GetAuthoritativeItemCountByDefinition(const int64 DefinitionId) const
{
	int64 Total = 0;
	for (const FMMOClientInventoryContainer& Container : AuthoritativeContainers)
	{
		for (const FMMOClientInventorySlot& Slot : Container.Slots)
		{
			if (Slot.ItemDefinitionId == DefinitionId) Total += Slot.Quantity;
		}
	}
	return static_cast<int32>(FMath::Clamp<int64>(Total, 0, MAX_int32));
}

int32 UInventoryComponent::FindItemIndex(const FString& ItemId) const
{
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index].ItemId == ItemId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

int32 UInventoryComponent::GetMaxStack(const FString& ItemId) const
{
	const UWorld* World = GetWorld();
	const UConfigManager* ConfigManager = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UConfigManager>() : nullptr;
	const FItemConfigRow* ItemConfig = ConfigManager ? ConfigManager->GetItemConfig(ItemId) : nullptr;
	return ItemConfig ? FMath::Max(1, ItemConfig->MaxStack) : 99;
}
