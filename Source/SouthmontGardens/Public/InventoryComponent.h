#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "InventoryComponent.generated.h"

class UInventoryComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInventoryChangedSignature);

/** One stack of an item, delta-replicated via FFastArraySerializer. */
USTRUCT(BlueprintType)
struct FInventoryEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category="Inventory")
	FName ItemID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category="Inventory")
	int32 Quantity = 0;

	void PreReplicatedRemove(const struct FInventoryList& InArraySerializer);
	void PostReplicatedAdd(const struct FInventoryList& InArraySerializer);
	void PostReplicatedChange(const struct FInventoryList& InArraySerializer);
};

USTRUCT()
struct FInventoryList : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FInventoryEntry> Items;

	UPROPERTY(NotReplicated)
	TObjectPtr<UInventoryComponent> OwnerComponent = nullptr;

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FInventoryEntry, FInventoryList>(Items, DeltaParms, *this);
	}
};

template<>
struct TStructOpsTypeTraits<FInventoryList> : public TStructOpsTypeTraitsBase2<FInventoryList>
{
	enum { WithNetDeltaSerializer = true };
};

/**
 * Server-authoritative slot inventory with per-entry delta replication
 * (FFastArraySerializer — only changed entries are sent, not the whole array).
 * Mutations are authority-only; drive them from server-side pickup/loot logic.
 * Replicates to the owning client only.
 */
UCLASS(ClassGroup=(Gameplay), meta=(BlueprintSpawnableComponent))
class SOUTHMONTGARDENS_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. Stacks onto an existing entry or opens a new slot. Returns false if full or invalid. */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool AddItem(FName ItemID, int32 Quantity);

	/** Server only. Returns false if the inventory does not hold the requested quantity. */
	UFUNCTION(BlueprintCallable, Category="Inventory")
	bool RemoveItem(FName ItemID, int32 Quantity);

	UFUNCTION(BlueprintPure, Category="Inventory")
	int32 GetItemCount(FName ItemID) const;

	UFUNCTION(BlueprintPure, Category="Inventory")
	bool HasItem(FName ItemID, int32 Quantity = 1) const { return GetItemCount(ItemID) >= Quantity; }

	UFUNCTION(BlueprintPure, Category="Inventory")
	int32 GetUsedSlots() const { return InventoryList.Items.Num(); }

	UFUNCTION(BlueprintPure, Category="Inventory")
	int32 GetMaxSlots() const { return MaxSlots; }

	/** Returns a copy of the current entries for UI iteration. */
	UFUNCTION(BlueprintPure, Category="Inventory")
	TArray<FInventoryEntry> GetItems() const { return InventoryList.Items; }

	/** Fired on server and owning client whenever any entry is added, changed, or removed. */
	UPROPERTY(BlueprintAssignable, Category="Inventory")
	FOnInventoryChangedSignature OnInventoryChanged;

	/** Internal — invoked by FastArray replication callbacks. */
	void NotifyInventoryChanged();

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Inventory", meta=(ClampMin="1"))
	int32 MaxSlots = 24;

	/** Per-slot stack cap applied to every item. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Inventory", meta=(ClampMin="1"))
	int32 MaxStackSize = 99;

	UPROPERTY(Replicated)
	FInventoryList InventoryList;
};
