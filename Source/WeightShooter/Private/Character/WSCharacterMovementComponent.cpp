#include "Character/WSCharacterMovementComponent.h"
#include "WeightShooter.h"

UWSCharacterMovementComponent::UWSCharacterMovementComponent()
{
}

void UWSCharacterMovementComponent::StartCustomMovement(EWSCustomMovementMode NewMode)
{
	SetMovementMode(MOVE_Custom, static_cast<uint8>(NewMode));
}

void UWSCharacterMovementComponent::PhysCustom(float deltaTime, int32 Iterations)
{
	Super::PhysCustom(deltaTime, Iterations);

	switch (static_cast<EWSCustomMovementMode>(CustomMovementMode))
	{
	case EWSCustomMovementMode::Mantle:
		PhysMantle(deltaTime, Iterations);
		break;
	case EWSCustomMovementMode::Vault:
		PhysVault(deltaTime, Iterations);
		break;
	case EWSCustomMovementMode::Climb:
		PhysClimb(deltaTime, Iterations);
		break;
	case EWSCustomMovementMode::Slide:
		PhysSlide(deltaTime, Iterations);
		break;
	case EWSCustomMovementMode::Grapple:
		PhysGrapple(deltaTime, Iterations);
		break;
	default:
		UE_LOG(LogWeightShooter, Warning, TEXT("PhysCustom: unhandled custom movement mode %d"), CustomMovementMode);
		break;
	}
}

// Milestone 5 (Docs/Roadmap.md): drives mantle via a root-motion montage with a Motion Warping
// target computed by UWSTraversalComponent from the ledge-detection trace.
void UWSCharacterMovementComponent::PhysMantle(float deltaTime, int32 Iterations)
{
}

// Milestone 5: same pattern as PhysMantle, shorter/faster arc.
void UWSCharacterMovementComponent::PhysVault(float deltaTime, int32 Iterations)
{
}

// Milestone 5: sustained root-motion-driven vertical movement along a detected climbable surface.
void UWSCharacterMovementComponent::PhysClimb(float deltaTime, int32 Iterations)
{
}

// Milestone 5: velocity-decay slide driven by ground friction/slope, gated by a minimum entry speed.
void UWSCharacterMovementComponent::PhysSlide(float deltaTime, int32 Iterations)
{
}

// Milestone 5-6: pull/swing velocity integration toward the attach point held by
// UWSGrappleComponent. Prototype this in an isolated test map first (Docs/Roadmap.md Milestone 5,
// Week 6) before tuning it here - grapple feel is the single highest-risk system in the project
// (Docs/TechnicalDesignDocument.md Step 14 Risk Register).
void UWSCharacterMovementComponent::PhysGrapple(float deltaTime, int32 Iterations)
{
}
