#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "WSCharacterMovementComponent.generated.h"

/**
 * Custom movement modes for traversal/grapple. All of them ride the CMC's built-in prediction
 * and reconciliation pipeline instead of being implemented as bespoke components that set
 * velocity/position directly - see Docs/TechnicalDesignDocument.md Step 4.6 / 4.7 for why this
 * matters under real latency.
 *
 * Milestone 1: enum + PhysCustom dispatch stub only. Populated starting Milestone 5.
 */
UENUM(BlueprintType)
enum class EWSCustomMovementMode : uint8
{
	None,
	Mantle,
	Vault,
	Climb,
	Slide,
	Grapple,
};

UCLASS()
class WEIGHTSHOOTER_API UWSCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UWSCharacterMovementComponent();

	UFUNCTION(BlueprintCallable, Category = "WeightShooter|Movement")
	void StartCustomMovement(EWSCustomMovementMode NewMode);

protected:
	virtual void PhysCustom(float deltaTime, int32 Iterations) override;

	virtual void PhysMantle(float deltaTime, int32 Iterations);
	virtual void PhysVault(float deltaTime, int32 Iterations);
	virtual void PhysClimb(float deltaTime, int32 Iterations);
	virtual void PhysSlide(float deltaTime, int32 Iterations);
	virtual void PhysGrapple(float deltaTime, int32 Iterations);
};
