#include "Abilities/WSStaminaSet.h"
#include "Net/UnrealNetwork.h"

UWSStaminaSet::UWSStaminaSet()
{
	InitStamina(100.f);
	InitMaxStamina(100.f);
	InitRegenRate(10.f);
}

void UWSStaminaSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UWSStaminaSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UWSStaminaSet, MaxStamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UWSStaminaSet, RegenRate, COND_None, REPNOTIFY_Always);
}

void UWSStaminaSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}
}

void UWSStaminaSet::OnRep_Stamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UWSStaminaSet, Stamina, OldValue);
}

void UWSStaminaSet::OnRep_MaxStamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UWSStaminaSet, MaxStamina, OldValue);
}

void UWSStaminaSet::OnRep_RegenRate(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UWSStaminaSet, RegenRate, OldValue);
}
