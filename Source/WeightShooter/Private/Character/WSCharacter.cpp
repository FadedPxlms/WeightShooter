#include "Character/WSCharacter.h"
#include "Character/WSCharacterMovementComponent.h"
#include "Character/Components/WSHealthComponent.h"
#include "Character/Components/WSStaminaComponent.h"
#include "Core/WSPlayerState.h"
#include "AbilitySystemComponent.h"

AWSCharacter::AWSCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UWSCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	HealthComponent = CreateDefaultSubobject<UWSHealthComponent>(TEXT("HealthComponent"));
	StaminaComponent = CreateDefaultSubobject<UWSStaminaComponent>(TEXT("StaminaComponent"));

	bReplicates = true;
}

UAbilitySystemComponent* AWSCharacter::GetAbilitySystemComponent() const
{
	if (const AWSPlayerState* WSPlayerState = GetPlayerState<AWSPlayerState>())
	{
		return WSPlayerState->GetAbilitySystemComponent();
	}

	return nullptr;
}

void AWSCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Server path.
	InitializeAbilitySystem();
}

void AWSCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// Client path - PlayerState (and therefore the ASC) is not guaranteed valid at
	// PossessedBy time on remote clients, only here.
	InitializeAbilitySystem();
}

void AWSCharacter::InitializeAbilitySystem()
{
	AWSPlayerState* WSPlayerState = GetPlayerState<AWSPlayerState>();
	if (!WSPlayerState)
	{
		return;
	}

	UAbilitySystemComponent* ASC = WSPlayerState->GetAbilitySystemComponent();
	if (!ASC)
	{
		return;
	}

	ASC->InitAbilityActorInfo(WSPlayerState, this);

	HealthComponent->InitializeWithAbilitySystem(ASC);
	StaminaComponent->InitializeWithAbilitySystem(ASC);
}
