#pragma once

#include "CoreMinimal.h"
#include "WSTypes.generated.h"

/**
 * Server-authoritative match phase. Replicated on AWSGameState (OnRep_MatchPhase).
 * See Docs/TechnicalDesignDocument.md Step 4.10 for the full state machine.
 */
UENUM(BlueprintType)
enum class EWSMatchPhase : uint8
{
	Preparing UMETA(DisplayName = "Preparing"),
	InProgress UMETA(DisplayName = "In Progress"),
	ExtractionActive UMETA(DisplayName = "Extraction Active"),
	Debrief UMETA(DisplayName = "Debrief"),
};
