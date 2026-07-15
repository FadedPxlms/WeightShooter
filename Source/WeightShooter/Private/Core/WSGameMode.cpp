#include "Core/WSGameMode.h"
#include "Core/WSGameState.h"
#include "WeightShooter.h"
#include "GameFramework/PlayerController.h"

AWSGameMode::AWSGameMode()
{
	GameStateClass = AWSGameState::StaticClass();
}

void AWSGameMode::BeginPlay()
{
	Super::BeginPlay();

	AdvancePhase(EWSMatchPhase::Preparing);
}

void AWSGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	// Milestone 1 stub: real implementation validates the requested loadout against the
	// Stash Subsystem / backend before the pawn is allowed to spawn combat-ready.
	// See Docs/TechnicalDesignDocument.md Step 4.1.
	UE_LOG(LogWeightShooter, Log, TEXT("AWSGameMode::PostLogin - %s joined."), *GetNameSafe(NewPlayer));
}

AActor* AWSGameMode::ChooseSpawnPoint(AController* Player)
{
	// Milestone 1 stub: real implementation picks from a weighted, pre-tagged spawn pool.
	// See Docs/TechnicalDesignDocument.md Step 4.10.
	return nullptr;
}

void AWSGameMode::AdvancePhase(EWSMatchPhase NewPhase)
{
	if (AWSGameState* WSGameState = GetGameState<AWSGameState>())
	{
		WSGameState->SetMatchPhase(NewPhase);
	}
}
