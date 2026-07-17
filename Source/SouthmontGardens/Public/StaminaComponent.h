#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StaminaComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStaminaChangedSignature, float, NewStamina, float, MaxStamina);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStaminaDepletedSignature);

/**
 * Server-authoritative stamina. Drains while bDraining is set (e.g. sprinting),
 * regenerates after RegenDelay seconds of disuse. Simulation runs server-only;
 * clients receive the replicated value and mirror UI off OnStaminaChanged.
 */
UCLASS(ClassGroup=(Gameplay), meta=(BlueprintSpawnableComponent))
class SOUTHMONTGARDENS_API UStaminaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStaminaComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintPure, Category="Stamina")
	float GetStamina() const { return Stamina; }

	UFUNCTION(BlueprintPure, Category="Stamina")
	float GetMaxStamina() const { return MaxStamina; }

	UFUNCTION(BlueprintPure, Category="Stamina")
	float GetStaminaPercent() const { return MaxStamina > 0.f ? Stamina / MaxStamina : 0.f; }

	/** Server only. Returns false if insufficient stamina; otherwise deducts immediately. */
	UFUNCTION(BlueprintCallable, Category="Stamina")
	bool ConsumeStamina(float Amount);

	/** Call from either side; routes to the server automatically. Enables/disables continuous drain (e.g. sprint). */
	UFUNCTION(BlueprintCallable, Category="Stamina")
	void SetDraining(bool bEnabled);

	/** Fired on server and owning client whenever the stamina value changes. */
	UPROPERTY(BlueprintAssignable, Category="Stamina")
	FOnStaminaChangedSignature OnStaminaChanged;

	/** Fired on server only when stamina hits zero while draining. */
	UPROPERTY(BlueprintAssignable, Category="Stamina")
	FOnStaminaDepletedSignature OnStaminaDepleted;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Stamina", meta=(ClampMin="1.0"))
	float MaxStamina = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Stamina", meta=(ClampMin="0.0"))
	float DrainRate = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Stamina", meta=(ClampMin="0.0"))
	float RegenRate = 15.f;

	/** Seconds of no spend before regen resumes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Stamina", meta=(ClampMin="0.0"))
	float RegenDelay = 1.5f;

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_SetDraining(bool bEnabled);

	UFUNCTION()
	void OnRep_Stamina();

private:
	UPROPERTY(ReplicatedUsing=OnRep_Stamina, VisibleInstanceOnly, BlueprintReadOnly, Category="Stamina")
	float Stamina = 0.f;

	bool bDraining = false;
	double LastSpendTime = -1000.0;

	/** Server only. Clamps, replicates, and broadcasts. */
	void SetStamina(float NewStamina);
};
