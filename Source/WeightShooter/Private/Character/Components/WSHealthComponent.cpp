#include "Character/Components/WSHealthComponent.h"
#include "AbilitySystemComponent.h"
#include "Abilities/WSHealthSet.h"

UWSHealthComponent::UWSHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UWSHealthComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UWSHealthComponent::InitializeWithAbilitySystem(UAbilitySystemComponent* InASC)
{
	if (!InASC || CachedASC == InASC)
	{
		return;
	}

	CachedASC = InASC;
	CachedASC->GetGameplayAttributeValueChangeDelegate(UWSHealthSet::GetHealthAttribute())
		.AddUObject(this, &UWSHealthComponent::HandleHealthAttributeChanged);
}

void UWSHealthComponent::HandleHealthAttributeChanged(const FOnAttributeChangeData& Data)
{
	OnHealthChanged.Broadcast(Data.NewValue, Data.NewValue - Data.OldValue);

	if (Data.NewValue <= 0.f && Data.OldValue > 0.f)
	{
		// Milestone 4: transition to State.Downed via GameplayEffect, start bleed-out timer,
		// then OnDied fires only if the bleed-out timer expires without a revive.
		OnDowned.Broadcast();
	}
}

bool UWSHealthComponent::IsDowned() const
{
	// Milestone 4 stub: real implementation queries the ASC's State.Downed Gameplay Tag.
	return false;
}

bool UWSHealthComponent::IsDead() const
{
	// Milestone 4 stub: real implementation queries the ASC's State.Dead Gameplay Tag.
	return false;
}

float UWSHealthComponent::GetHealth() const
{
	return CachedASC ? CachedASC->GetNumericAttribute(UWSHealthSet::GetHealthAttribute()) : 0.f;
}

float UWSHealthComponent::GetMaxHealth() const
{
	return CachedASC ? CachedASC->GetNumericAttribute(UWSHealthSet::GetMaxHealthAttribute()) : 0.f;
}
