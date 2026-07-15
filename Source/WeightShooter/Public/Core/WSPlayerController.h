#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "WSPlayerController.generated.h"

/**
 * The trust boundary for client input: gameplay-affecting requests leave this class only as
 * validated Server RPCs. See Docs/TechnicalDesignDocument.md Step 3 / Step 4.1.
 */
UCLASS()
class WEIGHTSHOOTER_API AWSPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/**
	 * Client requests deployment with a named loadout preset. Server validates the preset
	 * against the authoritative stash before allowing travel - see Step 4.10 / Step 4.11.
	 * Milestone 1: stub only, wired up in Milestone 7 (Extraction Loop).
	 */
	UFUNCTION(Server, Reliable, WithValidation, Category = "WeightShooter|Deployment")
	void Server_RequestDeploy(FName LoadoutPresetId);

protected:
	virtual void BeginPlay() override;
};
