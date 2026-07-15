#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WSHealthComponent.generated.h"

class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FWSOnHealthChanged, float, NewValue, float, Delta);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FWSOnDowned);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FWSOnDied);

/**
 * Gameplay-code-facing facade over the ASC/HealthSet so the rest of the codebase never touches
 * GAS internals directly. See Docs/TechnicalDesignDocument.md Step 6.
 * The actual replicated numeric attributes live on UWSHealthSet (owned by PlayerState).
 */
UCLASS(ClassGroup = (WeightShooter), meta = (BlueprintSpawnableComponent))
class WEIGHTSHOOTER_API UWSHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWSHealthComponent();

	UPROPERTY(BlueprintAssignable, Category = "WeightShooter|Health")
	FWSOnHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "WeightShooter|Health")
	FWSOnDowned OnDowned;

	UPROPERTY(BlueprintAssignable, Category = "WeightShooter|Health")
	FWSOnDied OnDied;

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Health")
	bool IsDowned() const;

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Health")
	bool IsDead() const;

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Health")
	float GetHealth() const;

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Health")
	float GetMaxHealth() const;

	/**
	 * Called from AWSCharacter::PossessedBy (server) and OnRep_PlayerState (client) - the
	 * ASC lives on PlayerState, so binding must happen at both of those points, not BeginPlay.
	 * See Docs/TechnicalDesignDocument.md Step 6 (AWSPlayerState) for why.
	 */
	void InitializeWithAbilitySystem(UAbilitySystemComponent* InASC);

protected:
	virtual void BeginPlay() override;

private:
	void HandleHealthAttributeChanged(const struct FOnAttributeChangeData& Data);

	UPROPERTY()
	TObjectPtr<UAbilitySystemComponent> CachedASC;
};
