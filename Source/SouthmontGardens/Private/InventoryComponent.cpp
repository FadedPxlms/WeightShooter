#include "InventoryComponent.h"

#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

void FInventoryEntry::PreReplicatedRemove(const FInventoryList& InArraySerializer)
{
	if (InArraySerializer.OwnerComponent)
	{
		InArraySerializer.OwnerComponent->NotifyInventoryChanged();
	}
}

void FInventoryEntry::PostReplicatedAdd(const FInventoryList& InArraySerializer)
{
	if (InArraySerializer.OwnerComponent)
	{
		InArraySerializer.OwnerComponent->NotifyInventoryChanged();
	}
}

void FInventoryEntry::PostReplicatedChange(const FInventoryList& InArraySerializer)
{
	if (InArraySerializer.OwnerComponent)
	{
		InArraySerializer.OwnerComponent->NotifyInventoryChanged();
	}
}

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	InventoryList.OwnerComponent = this;
}

void UInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UInventoryComponent, InventoryList, COND_OwnerOnly);
}

bool UInventoryComponent::AddItem(FName ItemID, int32 Quantity)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || ItemID.IsNone() || Quantity <= 0)
	{
		return false;
	}

	for (FInventoryEntry& Entry : InventoryList.Items)
	{
		if (Entry.ItemID == ItemID)
		{
			if (Entry.Quantity >= MaxStackSize)
			{
				return false;
			}

			Entry.Quantity = FMath::Min(Entry.Quantity + Quantity, MaxStackSize);
			InventoryList.MarkItemDirty(Entry);
			NotifyInventoryChanged();
			return true;
		}
	}

	if (InventoryList.Items.Num() >= MaxSlots)
	{
		return false;
	}

	FInventoryEntry NewEntry;
	NewEntry.ItemID = ItemID;
	NewEntry.Quantity = FMath::Min(Quantity, MaxStackSize);
	InventoryList.Items.Add(NewEntry);
	InventoryList.MarkArrayDirty();
	NotifyInventoryChanged();
	return true;
}

bool UInventoryComponent::RemoveItem(FName ItemID, int32 Quantity)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || ItemID.IsNone() || Quantity <= 0)
	{
		return false;
	}

	for (int32 Index = 0; Index < InventoryList.Items.Num(); ++Index)
	{
		FInventoryEntry& Entry = InventoryList.Items[Index];
		if (Entry.ItemID != ItemID)
		{
			continue;
		}

		if (Entry.Quantity < Quantity)
		{
			return false;
		}

		Entry.Quantity -= Quantity;

		if (Entry.Quantity <= 0)
		{
			InventoryList.Items.RemoveAt(Index);
			InventoryList.MarkArrayDirty();
		}
		else
		{
			InventoryList.MarkItemDirty(Entry);
		}

		NotifyInventoryChanged();
		return true;
	}

	return false;
}

int32 UInventoryComponent::GetItemCount(FName ItemID) const
{
	for (const FInventoryEntry& Entry : InventoryList.Items)
	{
		if (Entry.ItemID == ItemID)
		{
			return Entry.Quantity;
		}
	}

	return 0;
}

void UInventoryComponent::NotifyInventoryChanged()
{
	OnInventoryChanged.Broadcast();
}
