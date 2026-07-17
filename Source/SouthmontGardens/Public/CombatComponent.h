#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "CombatComponent.generated.h"

class UDamageType;
class UHealthComponent;
class UStaminaComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMeleePerformedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnShotFiredSignature, FVector, TraceEnd, bool, bHit);

/**
 * Server-authoritative combat: hitscan fire (client-aimed, server-validated and
 * server-traced) and melee sphere sweep. Damage flows through the engine damage
 * pipeline (ApplyPointDamage), so any actor with a UHealthComponent receives it.
 * Cosmetic events multicast to all clients for anim/VFX/SFX hookup.
 */
UCLASS(ClassGroup=(Gameplay), meta=(BlueprintSpawnableComponent))
class SOUTHMONTGARDENS_API UCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatComponent();

	/** Call from the owning client's input. Routes to the server automatically. */
	UFUNCTION(BlueprintCallable, Category="Combat")
	void Fire();

	/** Call from the owning client's input. Routes to the server automatically. */
	UFUNCTION(BlueprintCallable, Category="Combat")
	void Melee();

	/** Fired on server and all clients — bind melee montage/SFX here. */
	UPROPERTY(BlueprintAssignable, Category="Combat")
	FOnMeleePerformedSignature OnMeleePerformed;

	/** Fired on server and all clients — bind muzzle flash/tracer/impact FX here. */
	UPROPERTY(BlueprintAssignable, Category="Combat")
	FOnShotFiredSignature OnShotFired;

protected:
	virtual void BeginPlay() override;

	// --- Ranged ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Ranged", meta=(ClampMin="0.0"))
	float RangedDamage = 24.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Ranged", meta=(ClampMin="100.0"))
	float RangedRange = 10000.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Ranged", meta=(ClampMin="0.1"))
	float RoundsPerSecond = 8.f;

	/** Full cone angle in degrees applied to each shot direction. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Ranged", meta=(ClampMin="0.0"))
	float SpreadDegrees = 1.5f;

	// --- Melee ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Melee", meta=(ClampMin="0.0"))
	float MeleeDamage = 35.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Melee", meta=(ClampMin="10.0"))
	float MeleeRange = 180.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Melee", meta=(ClampMin="1.0"))
	float MeleeRadius = 45.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Melee", meta=(ClampMin="0.0"))
	float MeleeCooldown = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat|Melee", meta=(ClampMin="0.0"))
	float MeleeStaminaCost = 15.f;

	// --- Shared ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat")
	TSubclassOf<UDamageType> DamageTypeClass;

	/** Max distance the client-reported fire origin may deviate from the server-side pawn location. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Combat", meta=(ClampMin="50.0"))
	float MaxOriginDeviation = 300.f;

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_Fire(FVector_NetQuantize10 Origin, FVector_NetQuantizeNormal Direction);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_Melee();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_ShotFired(FVector_NetQuantize TraceEnd, bool bHit);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_MeleePerformed();

private:
	UPROPERTY(Transient)
	TObjectPtr<UHealthComponent> HealthComp;

	UPROPERTY(Transient)
	TObjectPtr<UStaminaComponent> StaminaComp;

	double LastFireTime = -1000.0;
	double LastMeleeTime = -1000.0;

	/** Server only. Validates cooldown/vitals, clamps origin, traces, applies damage. */
	void PerformFire(FVector Origin, FVector Direction);

	/** Server only. */
	void PerformMelee();

	bool IsOwnerAlive() const;
	void GetOwnerAim(FVector& OutOrigin, FVector& OutDirection) const;
};
