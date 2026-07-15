#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Core/WSTypes.h"
#include "WSGameState.generated.h"

/**
 * Replicated, match-wide state. Every client sees the same MatchPhase/ExtractionCountdown.
 * Per-player private data (inventory) does NOT belong here - see PlayerState instead.
 */
UCLASS()
class WEIGHTSHOOTER_API AWSGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	/** Server-only. Mutates MatchPhase and lets replication propagate OnRep_MatchPhase. */
	void SetMatchPhase(EWSMatchPhase NewPhase);

	UFUNCTION(BlueprintPure, Category = "WeightShooter|Match")
	EWSMatchPhase GetMatchPhase() const { return MatchPhase; }

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_MatchPhase();

private:
	UPROPERTY(ReplicatedUsing = OnRep_MatchPhase)
	EWSMatchPhase MatchPhase = EWSMatchPhase::Preparing;

	/** Seconds remaining on the active extraction countdown, 0 when no zone is active. */
	UPROPERTY(Replicated)
	float ExtractionCountdown = 0.f;
};
