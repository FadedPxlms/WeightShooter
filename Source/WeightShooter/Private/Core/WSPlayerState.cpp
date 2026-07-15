#include "Core/WSPlayerState.h"
#include "AbilitySystemComponent.h"
#include "Abilities/WSHealthSet.h"
#include "Abilities/WSStaminaSet.h"

AWSPlayerState::AWSPlayerState()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	HealthSet = CreateDefaultSubobject<UWSHealthSet>(TEXT("HealthSet"));
	StaminaSet = CreateDefaultSubobject<UWSStaminaSet>(TEXT("StaminaSet"));

	// PlayerState replicates at a slower default tick than Character; attributes need
	// timely updates for HUD/combat feedback.
	NetUpdateFrequency = 100.f;
}

UAbilitySystemComponent* AWSPlayerState::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}
