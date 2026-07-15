#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "WSStaminaSet.generated.h"

/**
 * Replicated Stamina attributes driving sprint/climb/grapple/dodge costs.
 * See Docs/TechnicalDesignDocument.md Step 4.5.
 */
UCLASS()
class WEIGHTSHOOTER_API UWSStaminaSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UWSStaminaSet();

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Stamina, Category = "Stamina")
	FGameplayAttributeData Stamina;
	ATTRIBUTE_ACCESSORS(UWSStaminaSet, Stamina)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxStamina, Category = "Stamina")
	FGameplayAttributeData MaxStamina;
	ATTRIBUTE_ACCESSORS(UWSStaminaSet, MaxStamina)

	/** Base regen rate before carry-weight/status-effect modifiers (Step 4.5). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_RegenRate, Category = "Stamina")
	FGameplayAttributeData RegenRate;
	ATTRIBUTE_ACCESSORS(UWSStaminaSet, RegenRate)

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	UFUNCTION()
	void OnRep_Stamina(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxStamina(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_RegenRate(const FGameplayAttributeData& OldValue);
};
