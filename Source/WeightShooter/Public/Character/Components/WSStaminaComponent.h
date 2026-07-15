#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WSStaminaComponent.generated.h"

class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FWSOnStaminaChanged, float, NewValue);

/**
 * Gameplay-code-facing facade over the ASC/StaminaSet. See Docs/TechnicalDesignDocument.md
 * Step 4.5 and Step 6. Actual replicated attributes live on UWSStaminaSet (PlayerState).
 */
UCLASS(ClassGroup = (WeightShooter), meta = (BlueprintSpawnableComponent))
class WEIGHTSHOOTER_API UWSStaminaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWSStaminaComponent();

	UPROPERTY(BlueprintAssignable, Category = "WeightShooter|Stamina")
	FWSOnStaminaChanged OnStaminaChanged;

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Stamina")
	bool CanAffordCost(float Cost) const;

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Stamina")
	float GetStamina() const;

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Stamina")
	float GetMaxStamina() const;

	/** See UWSHealthComponent::InitializeWithAbilitySystem for why this isn't done in BeginPlay. */
	void InitializeWithAbilitySystem(UAbilitySystemComponent* InASC);

protected:
	virtual void BeginPlay() override;

private:
	void HandleStaminaAttributeChanged(const struct FOnAttributeChangeData& Data);

	UPROPERTY()
	TObjectPtr<UAbilitySystemComponent> CachedASC;
};
