#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "WSHealthSet.generated.h"

/**
 * Replicated Health attributes. Server-authoritative modification only, via GameplayEffects -
 * never set Health directly from gameplay code. See Docs/TechnicalDesignDocument.md Step 4.4.
 */
UCLASS()
class WEIGHTSHOOTER_API UWSHealthSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UWSHealthSet();

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Health, Category = "Health")
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS(UWSHealthSet, Health)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxHealth, Category = "Health")
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS(UWSHealthSet, MaxHealth)

	/**
	 * Meta-attribute: GameplayEffects write incoming damage here, PostGameplayEffectExecute
	 * consumes it and applies the (already armor/resistance-modified) result to Health.
	 * Never replicated - it exists only for a single frame of effect execution.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Health")
	FGameplayAttributeData IncomingDamage;
	ATTRIBUTE_ACCESSORS(UWSHealthSet, IncomingDamage)

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;

	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);
};
