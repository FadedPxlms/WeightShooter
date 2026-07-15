#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/WSTypes.h"
#include "WSGameMode.generated.h"

/**
 * Server-only match rule authority. Never exists on clients - do not design client/UI code
 * that assumes it can reach this class. See Docs/TechnicalDesignDocument.md Step 3.
 */
UCLASS()
class WEIGHTSHOOTER_API AWSGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AWSGameMode();

	/** Advances the match phase and pushes the change to AWSGameState. Server-only. */
	UFUNCTION(BlueprintCallable, Category = "WeightShooter|Match")
	void AdvancePhase(EWSMatchPhase NewPhase);

protected:
	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/**
	 * Chooses a server-selected spawn point for the given controller. Never trust a
	 * client-reported spawn location - see Docs/TechnicalDesignDocument.md Step 4.10.
	 */
	virtual AActor* ChooseSpawnPoint(AController* Player);
};
