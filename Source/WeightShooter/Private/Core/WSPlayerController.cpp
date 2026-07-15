#include "Core/WSPlayerController.h"
#include "WeightShooter.h"

void AWSPlayerController::BeginPlay()
{
	Super::BeginPlay();
}

bool AWSPlayerController::Server_RequestDeploy_Validate(FName LoadoutPresetId)
{
	// Cheap sanity check only - the real ownership/capacity validation happens against the
	// Stash Subsystem in Milestone 7, never trust the client beyond this shape check.
	return !LoadoutPresetId.IsNone();
}

void AWSPlayerController::Server_RequestDeploy_Implementation(FName LoadoutPresetId)
{
	// Milestone 1 stub. Real implementation (Milestone 7):
	//   1. Look up LoadoutPresetId on this player's PlayerState / Stash Subsystem.
	//   2. Validate every referenced item instance still exists and is owned by this player.
	//   3. On success, ServerTravel/allocate a dedicated server session with the validated set.
	//   4. On failure, notify the client and do NOT travel.
	UE_LOG(LogWeightShooter, Log, TEXT("Server_RequestDeploy stub called with preset '%s'."), *LoadoutPresetId.ToString());
}
