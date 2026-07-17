#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

class UDamageType;
class AController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnHealthChangedSignature, float, NewHealth, float, MaxHealth, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnDeathSignature, AActor*, KilledActor, AActor*, Killer);

/**
 * Server-authoritative health. Hooks the engine damage pipeline (OnTakeAnyDamage)
 * so UGameplayStatics::ApplyDamage / ApplyPointDamage flow into it automatically.
 * Health and death state replicate to all clients (world health bars supported).
 */
UCLASS(ClassGroup=(Gameplay), meta=(BlueprintSpawnableComponent))
class SOUTHMONTGARDENS_API UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHealthComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category="Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category="Health")
	float GetMaxHealth() const { return MaxHealth; }

	UFUNCTION(BlueprintPure, Category="Health")
	float GetHealthPercent() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category="Health")
	bool IsAlive() const { return !bIsDead; }

	/** Server only. No-op on clients. */
	UFUNCTION(BlueprintCallable, Category="Health")
	void Heal(float Amount);

	/** Fired on server and all clients whenever health changes. */
	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnHealthChangedSignature OnHealthChanged;

	/** Fired on server and all clients when health reaches zero. Killer is only valid on the server. */
	UPROPERTY(BlueprintAssignable, Category="Health")
	FOnDeathSignature OnDeath;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Health", meta=(ClampMin="1.0"))
	float MaxHealth = 100.f;

	UPROPERTY(ReplicatedUsing=OnRep_Health, VisibleInstanceOnly, BlueprintReadOnly, Category="Health")
	float Health = 0.f;

	UPROPERTY(ReplicatedUsing=OnRep_IsDead, VisibleInstanceOnly, BlueprintReadOnly, Category="Health")
	bool bIsDead = false;

	UFUNCTION()
	void OnRep_Health(float OldHealth);

	UFUNCTION()
	void OnRep_IsDead();

	UFUNCTION()
	void HandleTakeAnyDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

private:
	/** Server only. Clamps, replicates, broadcasts, and handles death transition. */
	void SetHealth(float NewHealth, AActor* ChangeCauser);
};
