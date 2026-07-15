#include "Core/WSGameState.h"
#include "WeightShooter.h"
#include "Net/UnrealNetwork.h"

void AWSGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AWSGameState, MatchPhase);
	DOREPLIFETIME(AWSGameState, ExtractionCountdown);
}

void AWSGameState::SetMatchPhase(EWSMatchPhase NewPhase)
{
	if (!HasAuthority())
	{
		return;
	}

	if (MatchPhase == NewPhase)
	{
		return;
	}

	MatchPhase = NewPhase;
	OnRep_MatchPhase();
}

void AWSGameState::OnRep_MatchPhase()
{
	UE_LOG(LogWeightShooter, Log, TEXT("Match phase changed to %d"), static_cast<uint8>(MatchPhase));

	// Milestone 1 stub: real implementation broadcasts via the Gameplay Message Subsystem
	// so HUD/extraction-timer widgets react without holding a GameState reference directly.
	// See Docs/TechnicalDesignDocument.md Step 4.15.
}
