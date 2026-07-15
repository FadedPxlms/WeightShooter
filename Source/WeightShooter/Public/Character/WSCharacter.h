#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "WSCharacter.generated.h"

class UAbilitySystemComponent;
class UWSHealthComponent;
class UWSStaminaComponent;

/**
 * Thin composition root - per-life state only. Everything that must survive character
 * destruction (loadout, currency, XP) lives on PlayerState/backend, NOT here.
 * See Docs/TechnicalDesignDocument.md Step 3 and Step 4.2.
 *
 * Milestone 1-2 scaffold: movement + Health/Stamina wiring only. Combat/Inventory/Equipment/
 * Interaction/Traversal/Grapple components are added starting Milestone 3 (Docs/Roadmap.md) -
 * they are deliberately not stubbed here to avoid churn once their real interfaces are designed.
 */
UCLASS()
class WEIGHTSHOOTER_API AWSCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AWSCharacter(const FObjectInitializer& ObjectInitializer);

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Character")
	UWSHealthComponent* GetHealthComponent() const { return HealthComponent; }

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Character")
	UWSStaminaComponent* GetStaminaComponent() const { return StaminaComponent; }

protected:
	//~ Begin APawn interface
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	//~ End APawn interface

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WeightShooter|Components")
	TObjectPtr<UWSHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WeightShooter|Components")
	TObjectPtr<UWSStaminaComponent> StaminaComponent;

private:
	/**
	 * The ASC lives on PlayerState (see AWSPlayerState), not here. This must run both server-side
	 * (PossessedBy) and client-side (OnRep_PlayerState) - a near-universal GAS multiplayer gotcha
	 * if only one path is implemented. See Docs/TechnicalDesignDocument.md Step 6.
	 */
	void InitializeAbilitySystem();
};
