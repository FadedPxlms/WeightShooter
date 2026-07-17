#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Curves/CurveFloat.h"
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

	/** Evaluates SpeedMultiplierCurve at the current encumbrance percent (0-1). Feed into Mover's max speed. */
	UFUNCTION(BlueprintPure, Category="Weight|Movement")
	float GetSpeedMultiplier() const;

	/** Evaluates StaminaDrainMultiplierCurve at the current encumbrance percent (0-1). Multiply stamina drain by this. */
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

	/**
	 * Maps encumbrance percent (X: 0-1) to a movement speed multiplier (Y), evaluated
	 * in the curve editor. Unset falls back to a linear lerp down to SpeedMultiplierFloor.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight|Movement")
	TObjectPtr<UCurveFloat> SpeedMultiplierCurve;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight|Movement", meta=(ClampMin="0.0", ClampMax="1.0"))
	float SpeedMultiplierFloor = 0.5f;

	/**
	 * Maps encumbrance percent (X: 0-1) to a stamina drain multiplier (Y), evaluated
	 * in the curve editor. Unset falls back to a linear lerp up to StaminaDrainMultiplierCeiling.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight|Stamina")
	TObjectPtr<UCurveFloat> StaminaDrainMultiplierCurve;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Weight|Stamina", meta=(ClampMin="1.0"))
	float StaminaDrainMultiplierCeiling = 2.f;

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
