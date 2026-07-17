#include "StaminaComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UStaminaComponent::UStaminaComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UStaminaComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority())
	{
		Stamina = MaxStamina;
		OnStaminaChanged.Broadcast(Stamina, MaxStamina);
	}
	else
	{
		// Drain/regen simulation is server-only; clients receive replicated values.
		SetComponentTickEnabled(false);
	}
}

void UStaminaComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UStaminaComponent, Stamina, COND_OwnerOnly);
}

void UStaminaComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const double Now = World->GetTimeSeconds();

	if (bDraining && Stamina > 0.f)
	{
		LastSpendTime = Now;
		SetStamina(Stamina - DrainRate * DeltaTime);

		if (Stamina <= 0.f)
		{
			bDraining = false;
			OnStaminaDepleted.Broadcast();
		}
	}
	else if (Stamina < MaxStamina && (Now - LastSpendTime) >= RegenDelay)
	{
		SetStamina(Stamina + RegenRate * DeltaTime);
	}
}

bool UStaminaComponent::ConsumeStamina(float Amount)
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || Amount <= 0.f)
	{
		return false;
	}

	if (Stamina < Amount)
	{
		return false;
	}

	LastSpendTime = GetWorld() ? GetWorld()->GetTimeSeconds() : LastSpendTime;
	SetStamina(Stamina - Amount);
	return true;
}

void UStaminaComponent::SetDraining(bool bEnabled)
{
	if (GetOwnerRole() < ROLE_Authority)
	{
		Server_SetDraining(bEnabled);
		return;
	}

	bDraining = bEnabled && Stamina > 0.f;
}

bool UStaminaComponent::Server_SetDraining_Validate(bool bEnabled)
{
	return true;
}

void UStaminaComponent::Server_SetDraining_Implementation(bool bEnabled)
{
	SetDraining(bEnabled);
}

void UStaminaComponent::SetStamina(float NewStamina)
{
	const float OldStamina = Stamina;
	Stamina = FMath::Clamp(NewStamina, 0.f, MaxStamina);

	if (!FMath::IsNearlyEqual(OldStamina, Stamina))
	{
		OnStaminaChanged.Broadcast(Stamina, MaxStamina);
	}
}

void UStaminaComponent::OnRep_Stamina()
{
	OnStaminaChanged.Broadcast(Stamina, MaxStamina);
}
