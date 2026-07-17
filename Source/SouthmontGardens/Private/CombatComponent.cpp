#include "CombatComponent.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/Pawn.h"
#include "HealthComponent.h"
#include "Kismet/GameplayStatics.h"
#include "StaminaComponent.h"

UCombatComponent::UCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	DamageTypeClass = UDamageType::StaticClass();
}

void UCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		HealthComp = Owner->FindComponentByClass<UHealthComponent>();
		StaminaComp = Owner->FindComponentByClass<UStaminaComponent>();
	}
}

void UCombatComponent::Fire()
{
	FVector Origin;
	FVector Direction;
	GetOwnerAim(Origin, Direction);

	if (GetOwnerRole() < ROLE_Authority)
	{
		Server_Fire(Origin, Direction);
	}
	else
	{
		PerformFire(Origin, Direction);
	}
}

void UCombatComponent::Melee()
{
	if (GetOwnerRole() < ROLE_Authority)
	{
		Server_Melee();
	}
	else
	{
		PerformMelee();
	}
}

bool UCombatComponent::Server_Fire_Validate(FVector_NetQuantize10 Origin, FVector_NetQuantizeNormal Direction)
{
	return !Direction.IsNearlyZero();
}

void UCombatComponent::Server_Fire_Implementation(FVector_NetQuantize10 Origin, FVector_NetQuantizeNormal Direction)
{
	PerformFire(Origin, Direction);
}

bool UCombatComponent::Server_Melee_Validate()
{
	return true;
}

void UCombatComponent::Server_Melee_Implementation()
{
	PerformMelee();
}

void UCombatComponent::PerformFire(FVector Origin, FVector Direction)
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || !IsOwnerAlive())
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	if (Now - LastFireTime < 1.0 / RoundsPerSecond)
	{
		return;
	}
	LastFireTime = Now;

	// Reject client-reported origins that stray too far from the server-side pawn.
	if (FVector::DistSquared(Origin, Owner->GetActorLocation()) > FMath::Square(MaxOriginDeviation))
	{
		FVector ServerOrigin;
		FVector ServerDirection;
		GetOwnerAim(ServerOrigin, ServerDirection);
		Origin = ServerOrigin;
	}

	Direction = Direction.GetSafeNormal();
	if (SpreadDegrees > 0.f)
	{
		Direction = FMath::VRandCone(Direction, FMath::DegreesToRadians(SpreadDegrees * 0.5f));
	}

	const FVector TraceEnd = Origin + Direction * RangedRange;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CombatFire), /*bTraceComplex=*/ true);
	QueryParams.AddIgnoredActor(Owner);

	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, Origin, TraceEnd, ECC_Visibility, QueryParams);

	if (bHit && Hit.GetActor())
	{
		APawn* OwnerPawn = Cast<APawn>(Owner);
		AController* InstigatorController = OwnerPawn ? OwnerPawn->GetController() : nullptr;

		UGameplayStatics::ApplyPointDamage(
			Hit.GetActor(),
			RangedDamage,
			Direction,
			Hit,
			InstigatorController,
			Owner,
			DamageTypeClass);
	}

	Multicast_ShotFired(bHit ? FVector(Hit.ImpactPoint) : TraceEnd, bHit);
}

void UCombatComponent::PerformMelee()
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	if (!World || !Owner || !IsOwnerAlive())
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	if (Now - LastMeleeTime < MeleeCooldown)
	{
		return;
	}

	if (StaminaComp && MeleeStaminaCost > 0.f && !StaminaComp->ConsumeStamina(MeleeStaminaCost))
	{
		return;
	}
	LastMeleeTime = Now;

	const FVector Start = Owner->GetActorLocation();
	const FVector End = Start + Owner->GetActorForwardVector() * MeleeRange;

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(CombatMelee), /*bTraceComplex=*/ false);
	QueryParams.AddIgnoredActor(Owner);

	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(
		Hits,
		Start,
		End,
		FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(MeleeRadius),
		QueryParams);

	APawn* OwnerPawn = Cast<APawn>(Owner);
	AController* InstigatorController = OwnerPawn ? OwnerPawn->GetController() : nullptr;

	TSet<AActor*> DamagedActors;
	for (const FHitResult& Hit : Hits)
	{
		AActor* HitActor = Hit.GetActor();
		if (!HitActor || DamagedActors.Contains(HitActor))
		{
			continue;
		}
		DamagedActors.Add(HitActor);

		UGameplayStatics::ApplyPointDamage(
			HitActor,
			MeleeDamage,
			Owner->GetActorForwardVector(),
			Hit,
			InstigatorController,
			Owner,
			DamageTypeClass);
	}

	Multicast_MeleePerformed();
}

bool UCombatComponent::IsOwnerAlive() const
{
	return !HealthComp || HealthComp->IsAlive();
}

void UCombatComponent::GetOwnerAim(FVector& OutOrigin, FVector& OutDirection) const
{
	OutOrigin = FVector::ZeroVector;
	OutDirection = FVector::ForwardVector;

	if (const AActor* Owner = GetOwner())
	{
		FRotator ViewRotation;
		Owner->GetActorEyesViewPoint(OutOrigin, ViewRotation);
		OutDirection = ViewRotation.Vector();
	}
}

void UCombatComponent::Multicast_ShotFired_Implementation(FVector_NetQuantize TraceEnd, bool bHit)
{
	OnShotFired.Broadcast(TraceEnd, bHit);
}

void UCombatComponent::Multicast_MeleePerformed_Implementation()
{
	OnMeleePerformed.Broadcast();
}
