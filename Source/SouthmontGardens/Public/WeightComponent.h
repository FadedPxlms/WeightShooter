#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "WeightComponent.generated.h"

class UInventoryComponent;

/** Per-item weight, keyed by the same FName ItemID used as the DataTable row name. */
USTRUCT(BlueprintType)
struct SOUTHMONTGARDENS_API FItemWeightRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight", meta=(ClampMin="0.0"))
	float Weight = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeightChangedSignature, float, NewWeight, float, MaxWeight);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEncumbranceStateChangedSignature, bool, bIsOverEncumbered);

/**
 * Server-authoritative carry weight, derived from a sibling UInventoryComponent.
 * Recomputes whenever the inventory changes and replicates only the resulting
 * scalar to every client (not the full inventory), so simulated proxies can
 * reflect load-bearing movement without seeing the owner's item list.
 *
 * This component does not touch Mover or UStaminaComponent directly. Query
 * GetSpeedMultiplier() / GetStaminaDrainMultiplier() from your Mover movement
 * modifier / Anim Blueprint / stamina spend logic and apply them there.
 */
UCLASS(ClassGroup=(Gameplay), meta=(BlueprintSpawnableComponent))
class SOUTHMONTGARDENS_API UWeightComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeightComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category="Weight")
	float GetCurrentWeight() const { return CurrentWeight; }

	UFUNCTION(BlueprintPure, Category="Weight")
	float GetMaxCarryWeight() const { return MaxCarryWeight; }

	UFUNCTION(BlueprintPure, Category="Weight")
	float GetEncumbrancePercent() const { return MaxCarryWeight > 0.f ? CurrentWeight / MaxCarryWeight : 0.f; }

	UFUNCTION(BlueprintPure, Category="Weight")
	bool IsOverEncumbered() const { return GetEncumbrancePercent() >= OverEncumberedThreshold; }

	/** 1.0 at no load, lerping down to SpeedMultiplierAtMaxWeight at full capacity. Feed into Mover's max speed. */
	UFUNCTION(BlueprintPure, Category="Weight|Movement")
	float GetSpeedMultiplier() const;

	/** 1.0 at no load, lerping up to StaminaDrainMultiplierAtMaxWeight at full capacity. Multiply stamina drain by this. */
	UFUNCTION(BlueprintPure, Category="Weight|Stamina")
	float GetStaminaDrainMultiplier() const;

	/** Server only. Recomputes from the sibling inventory component; call if item weights change at runtime. */
	UFUNCTION(BlueprintCallable, Category="Weight")
	void RefreshWeight();

	/** Fired on server and all clients whenever the carried weight changes. */
	UPROPERTY(BlueprintAssignable, Category="Weight")
	FOnWeightChangedSignature OnWeightChanged;

	/** Fired on server and all clients when crossing the OverEncumberedThreshold in either direction. */
	UPROPERTY(BlueprintAssignable, Category="Weight")
	FOnEncumbranceStateChangedSignature OnEncumbranceStateChanged;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight", meta=(ClampMin="0.0"))
	float MaxCarryWeight = 60.f;

	/** Row name looked up per FInventoryEntry::ItemID. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight")
	TObjectPtr<UDataTable> ItemWeightTable;

	/** Fraction of MaxCarryWeight (0-1+) at which IsOverEncumbered() becomes true. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight", meta=(ClampMin="0.0"))
	float OverEncumberedThreshold = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight|Movement", meta=(ClampMin="0.0", ClampMax="1.0"))
	float SpeedMultiplierAtMaxWeight = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight|Stamina", meta=(ClampMin="1.0"))
	float StaminaDrainMultiplierAtMaxWeight = 2.f;

	UFUNCTION()
	void OnRep_CurrentWeight();

private:
	UPROPERTY(ReplicatedUsing=OnRep_CurrentWeight, VisibleInstanceOnly, BlueprintReadOnly, Category="Weight")
	float CurrentWeight = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> InventoryComp;

	bool bWasOverEncumbered = false;

	UFUNCTION()
	void HandleInventoryChanged();

	float LookupItemWeight(FName ItemID) const;

	/** Server only. Clamps, replicates, and broadcasts weight/encumbrance transitions. */
	void SetCurrentWeight(float NewWeight);

	void BroadcastWeightState();
};
