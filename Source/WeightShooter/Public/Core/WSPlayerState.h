#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "WSPlayerState.generated.h"

class UAbilitySystemComponent;
class UWSHealthSet;
class UWSStaminaSet;

/**
 * Owns the Ability System Component so it survives character death/respawn (standard GAS
 * multiplayer pattern - see Docs/TechnicalDesignDocument.md Step 3 and Step 6).
 */
UCLASS()
class WEIGHTSHOOTER_API AWSPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AWSPlayerState();

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Abilities")
	UWSHealthSet* GetHealthSet() const { return HealthSet; }

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Abilities")
	UWSStaminaSet* GetStaminaSet() const { return StaminaSet; }

protected:
	/**
	 * Lives on PlayerState, not Character, precisely because it must survive the pawn being
	 * destroyed on death (downed -> dead -> respawn). See Step 3 technical boundaries.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WeightShooter|Abilities")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY()
	TObjectPtr<UWSHealthSet> HealthSet;

	UPROPERTY()
	TObjectPtr<UWSStaminaSet> StaminaSet;
};
