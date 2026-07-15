#include "Character/Components/WSStaminaComponent.h"
#include "AbilitySystemComponent.h"
#include "Abilities/WSStaminaSet.h"

UWSStaminaComponent::UWSStaminaComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UWSStaminaComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UWSStaminaComponent::InitializeWithAbilitySystem(UAbilitySystemComponent* InASC)
{
	if (!InASC || CachedASC == InASC)
	{
		return;
	}

	CachedASC = InASC;
	CachedASC->GetGameplayAttributeValueChangeDelegate(UWSStaminaSet::GetStaminaAttribute())
		.AddUObject(this, &UWSStaminaComponent::HandleStaminaAttributeChanged);
}

void UWSStaminaComponent::HandleStaminaAttributeChanged(const FOnAttributeChangeData& Data)
{
	OnStaminaChanged.Broadcast(Data.NewValue);
}

bool UWSStaminaComponent::CanAffordCost(float Cost) const
{
	return GetStamina() >= Cost;
}

float UWSStaminaComponent::GetStamina() const
{
	return CachedASC ? CachedASC->GetNumericAttribute(UWSStaminaSet::GetStaminaAttribute()) : 0.f;
}

float UWSStaminaComponent::GetMaxStamina() const
{
	return CachedASC ? CachedASC->GetNumericAttribute(UWSStaminaSet::GetMaxStaminaAttribute()) : 0.f;
}
